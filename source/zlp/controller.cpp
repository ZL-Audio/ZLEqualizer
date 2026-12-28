// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "controller.hpp"

#include <cmath>
#include <functional>

namespace zlp {
    namespace {
        namespace hn = hwy::HWY_NAMESPACE;

        constexpr double kMinAutoDB = -80.0;
        const double kMinAutoPower = std::pow(10.0, kMinAutoDB * 0.1);
        constexpr double kMinRelativePower = 1e-12; // -120 dB

        double getBlockPower(const std::span<double*> channels, const size_t num_samples) {
            double power = 0.0;
            for (const auto* channel : channels) {
                power += zldsp::vector::sum_sqr(channel, num_samples) / static_cast<double>(num_samples);
            }
            return power;
        }

        template <FilterStereo stereo>
        HWY_INLINE void processOutputMS(double* HWY_RESTRICT left, double* HWY_RESTRICT right,
                                        const size_t num_samples, const double gain) {
            static_assert(stereo == FilterStereo::kMid || stereo == FilterStereo::kSide);
            static constexpr hn::ScalableTag<double> d;
            static constexpr size_t lanes = hn::MaxLanes(d);
            const auto v_gain = hn::Set(d, gain);
            size_t i = 0;
            for (; i + lanes <= num_samples; i += lanes) {
                const auto l = hn::LoadU(d, left + i);
                const auto r = hn::LoadU(d, right + i);
                if constexpr (stereo == FilterStereo::kMid) {
                    const auto mid = hn::Mul(v_gain, hn::Add(l, r));
                    hn::StoreU(mid, d, left + i);
                    hn::StoreU(mid, d, right + i);
                } else {
                    const auto side = hn::Mul(v_gain, hn::Sub(l, r));
                    hn::StoreU(side, d, left + i);
                    hn::StoreU(hn::Neg(side), d, right + i);
                }
            }
            for (; i < num_samples; ++i) {
                if constexpr (stereo == FilterStereo::kMid) {
                    const auto mid = gain * (left[i] + right[i]);
                    left[i] = mid;
                    right[i] = mid;
                } else {
                    const auto side = gain * (left[i] - right[i]);
                    left[i] = side;
                    right[i] = -side;
                }
            }
        }
    }

    Controller::Controller(juce::AudioProcessor& processor) :
        p_ref_(processor) {
        not_off_total_.reserve(kBandNum);
        for (auto& v : not_off_indices_) {
            v.reserve(kBandNum);
        }
        for (auto& f : side_emptys_) {
            f.setFilterType(zldsp::filter::kBandPass);
        }
    }

    Controller::~Controller() {
        cancelPendingUpdate();
    }

    void Controller::setEditorON(const bool editor_on) {
        // keep the first enable under prepare_mutex_ so a concurrent prepare() sees the request
        std::unique_lock lock{prepare_mutex_, std::defer_lock};
        if (editor_on && !analyzer_initialized_.load(std::memory_order::acquire)) {
            lock.lock();
            if (isPrepared() && !analyzer_initialized_.load(std::memory_order::relaxed)) {
                prepareAnalyzerLocked();
            }
        }
        editor_on_.store(editor_on, std::memory_order::release);
        to_update_ui_.signal();
        to_update_.signal();
    }

    void Controller::prepareAnalyzerLocked() {
        analyzer_sender_.prepare(prepared_sample_rate_, prepared_max_num_samples_, {2, 2, 2}, 0.1);
        for (size_t stream = 0; stream < kAnalyzerStreamNum; ++stream) {
            analyzer_sender_.setON(stream, true);
        }
        analyzer_initialized_.store(true, std::memory_order::release);
    }

    double Controller::getRequestedDelaySeconds() const {
        const auto seconds = delay_second_.load(std::memory_order::relaxed);
        return seconds > 1e-6 ? seconds : 0.0;
    }

    bool Controller::updateLatency(const FIREngine* engine, const int delay_samples) {
        const int total = delay_samples + (engine != nullptr ? engine->fir.getLatency() : 0);
        return latency_samples_.exchange(total, std::memory_order::acq_rel) != total;
    }

    void Controller::publishLatency() {
        using State = LatencyPublishState;
        // only the caller that sees idle publishes
        if (latency_publish_state_.exchange(State::kPending, std::memory_order::acq_rel) != State::kIdle) {
            return;
        }
        // include all pending requests before reading the latency
        latency_publish_state_.exchange(State::kPublishing, std::memory_order::acq_rel);
        const auto target = latency_samples_.load(std::memory_order::acquire);
        if (p_ref_.getLatencySamples() != target) {
            p_ref_.setLatencySamples(target);
        }
        // defer requests made during the host callback until it returns
        if (latency_publish_state_.exchange(State::kIdle, std::memory_order::acq_rel) == State::kPending) {
            triggerAsyncUpdate();
        }
    }

    std::unique_ptr<Controller::FIREngine> Controller::createFIREngine(const size_t slot, const double sample_rate) {
        std::unique_ptr<FIREngine> engine;
        switch (slot) {
        case 0:
            engine = std::make_unique<FIREngine>(
                std::make_unique<zldsp::filter::MatchCalculator<kBandNum, kFilterSize>>(), 9, 2);
            break;
        case 1:
            engine = std::make_unique<FIREngine>(
                std::make_unique<zldsp::filter::MixedCalculator<kBandNum, kFilterSize>>(), 10, 16);
            break;
        case 2:
            engine = std::make_unique<FIREngine>(
                std::make_unique<zldsp::filter::ZeroCalculator<kBandNum, kFilterSize>>(), 13, 0);
            break;
        default:
            return nullptr;
        }
        engine->prepare(sample_rate);
        return engine;
    }

    Controller::FIREngine* Controller::prepareRequestedFIRLocked() {
        const auto structure = filter_structure_.load(std::memory_order::seq_cst);
        if (!isPrepared() || !isFIRStructure(structure)) {
            return nullptr;
        }
        const auto slot = firModeIndex(structure);
        if (owned_res_designers_ == nullptr) {
            owned_res_designers_ = std::make_unique<FIRDesigners>();
            owned_res_designers_->prepare(prepared_sample_rate_);
            ready_res_designers_.store(owned_res_designers_.get(), std::memory_order::release);
        }
        if (owned_fir_engines_[slot] == nullptr) {
            owned_fir_engines_[slot] = createFIREngine(slot, prepared_sample_rate_);
            ready_fir_engines_[slot].store(owned_fir_engines_[slot].get(), std::memory_order::seq_cst);
            to_update_.signal();
        }
        return owned_fir_engines_[slot].get();
    }

    void Controller::prepareLatencyLocked() {
        // report the requested latency before the first audio block
        const auto* engine = prepareRequestedFIRLocked();
        const auto delay_samples = static_cast<int>(std::round(getRequestedDelaySeconds() * prepared_sample_rate_));
        updateLatency(engine, delay_samples);
        to_update_.signal();
    }

    void Controller::preparePendingFIRForStoppedRestore() {
        {
            std::scoped_lock lock{prepare_mutex_};
            if (!isPrepared()) {
                return;
            }
            prepareLatencyLocked();
        }
        publishLatency();
    }

    void Controller::prepare(const double sample_rate, const size_t max_num_samples) {
        c_filter_structure_ = kMinimum;
        c_active_fir_ = nullptr;
        c_res_designers_ = nullptr;
        if (!std::isfinite(sample_rate) || sample_rate <= 0.0) {
            {
                std::scoped_lock lock{prepare_mutex_};
                prepared_.store(false, std::memory_order::seq_cst);
                cancelPendingUpdate();
                updateLatency(nullptr, 0);
            }
            publishLatency();
            return;
        }

        sample_rate_ = sample_rate;
        side_ms_buffer_.prepare(max_num_samples);
        side_buffer_.prepare(max_num_samples);
        parallel_dry_.prepare(max_num_samples);
        parallel_scratch_.prepare(max_num_samples);
        pre_main_buffer_.prepare(max_num_samples);
        solo_buffer_.prepare(max_num_samples);
        transition_input_.prepare(max_num_samples);
        transition_previous_.prepare(max_num_samples);
        for (auto& transition : transitions_) {
            transition.prepare(sample_rate, max_num_samples);
        }
        allow_transitions_ = false;

        for (size_t i = 0; i < kBandNum; ++i) {
            updateFilterParameters(i);
            updateSideFilterParameters(i);
        }

        for (size_t i = 0; i < kBandNum; ++i) {
            dynamic_side_handlers_[i].prepare(sample_rate, 41. / 1000.);
            tdf_filters_[i].prepare(sample_rate, 2, max_num_samples);
            svf_filters_[i].prepare(sample_rate, 2, max_num_samples);
            parallel_filters_[i].prepare(sample_rate, 2, max_num_samples);
            scaled_pass_filters_[i].setScale<true>(c_scales_[i]);
            scaled_pass_filters_[i].prepare(sample_rate, 2);
            if (zldsp::filter::isScaledPass(filter_paras_[i].filter_type)) {
                scaled_pass_filters_[i].forceUpdate(filter_paras_[i]);
            } else {
                tdf_filters_[i].getFilter().forceUpdate(filter_paras_[i]);
                svf_filters_[i].getFilter().forceUpdate(filter_paras_[i]);
                parallel_filters_[i].getFilter().forceUpdate(filter_paras_[i]);
            }
            side_filters_[i].prepare(sample_rate, 2, max_num_samples);
            side_filters_[i].forceUpdate(side_filter_paras_[i]);
        }

        relative_powers_.fill(0.0);
        auto_window_samples_ = std::max(size_t{1}, static_cast<size_t>(std::round(0.020 * sample_rate)));
        const auto window_seconds = static_cast<double>(auto_window_samples_) / sample_rate;
        const auto decay = std::pow(0.9, window_seconds);
        for (auto& state : auto_threshold_states_) {
            state.window = {};
            state.histogram.setDecay(decay);
        }

        solo_filter_.prepare(sample_rate, 2, max_num_samples);
        solo_gain_.prepare(sample_rate, max_num_samples, 0.5);
        updateSoloFilter<true>(c_solo_.side ? side_filter_paras_[c_solo_.idx] : filter_paras_[c_solo_.idx]);

        loudness_matcher_.prepare(sample_rate, 2);
        sgc_gain_.prepare(sample_rate, max_num_samples, 0.5);
        output_gain_.prepare(sample_rate, max_num_samples, 0.5);

        delay_.prepare(sample_rate, max_num_samples, 2, 0.021);

        to_update_dynamic_.signal();
        to_update_delay_.signal();
        to_update_output_.signal();

        {
            std::scoped_lock lock{prepare_mutex_};
            const bool sample_rate_changed = (prepared_sample_rate_ <= 0.0)
                || std::not_equal_to<double>{}(prepared_sample_rate_, sample_rate);
            if (sample_rate_changed) {
                prepared_sample_rate_ = sample_rate;
                for (auto& ready : ready_fir_engines_) {
                    ready.store(nullptr, std::memory_order::seq_cst);
                }
                ready_res_designers_.store(nullptr, std::memory_order::release);
                for (auto& owned : owned_fir_engines_) {
                    owned.reset();
                }
                owned_res_designers_.reset();
            } else {
                for (auto& owned : owned_fir_engines_) {
                    if (owned != nullptr) {
                        owned->fir.reset();
                    }
                }
            }
            prepared_max_num_samples_ = max_num_samples;
            if (analyzer_initialized_.load(std::memory_order::relaxed)
                || editor_on_.load(std::memory_order::acquire)) {
                prepareAnalyzerLocked();
            }
            // enable async updates before reading the request to avoid missing a concurrent change
            prepared_.store(true, std::memory_order::seq_cst);
            prepareLatencyLocked();
        }
        publishLatency();
    }

    void Controller::setMonoInputs(const bool main_mono, const bool side_mono) {
        if (c_main_mono_ != main_mono) {
            c_main_mono_ = main_mono;
            to_update_lrms_.signal();
            to_update_output_.signal();
            to_update_.signal();
        }
        if (c_side_mono_ != side_mono) {
            c_side_mono_ = side_mono;
            side_layout_changed_ = true;
            to_update_.signal();
        }
    }

    void Controller::prepareBuffer() {
        if (!to_update_.check()) {
            return;
        }
        if (to_update_ui_.check()) {
            prepareUIStatus();
        }
        const auto previous_structure = c_filter_structure_;
        prepareStatus();
        if (to_update_dynamic_.check()) {
            prepareDynamics();
        }
        const bool update_lrms = to_update_lrms_.check();
        prepareFilters(previous_structure != c_filter_structure_, update_lrms);
        if (update_lrms) {
            prepareLRMS();
            to_update_correction_indices_ = true;
        }
        if (c_active_fir_ != nullptr) {
            prepareCorrection();
        }
        prepareDynamicParameters();
        if (to_update_output_.check()) {
            prepareOutput();
        }
        // a stopped restore may have reported a different mode even if the active FIR stayed the same
        if (updateLatency(c_active_fir_, delay_.getDelayInSamples())) {
            triggerAsyncUpdate();
        }
        allow_transitions_ = true;
    }

    void Controller::prepareUIStatus() {
        c_editor_on_ = editor_on_.load(std::memory_order::acquire);
        c_match_bypass_on_ = match_bypass_on_.load(std::memory_order::relaxed);
    }

    void Controller::prepareStatus() {
        const auto requested_structure = filter_structure_.load(std::memory_order::relaxed);
        to_update_correction_indices_ = false;
        bool structure_changed = false;
        if (c_filter_structure_ != requested_structure) {
            FIREngine* next_fir = nullptr;
            FIRDesigners* next_designers = nullptr;
            bool can_switch = true;
            if (isFIRStructure(requested_structure)) {
                const auto slot = firModeIndex(requested_structure);
                next_fir = ready_fir_engines_[slot].load(std::memory_order::acquire);
                next_designers = ready_res_designers_.load(std::memory_order::acquire);
                if (next_fir == nullptr || next_designers == nullptr) {
                    can_switch = false;
                    triggerAsyncUpdate();
                }
            }
            if (can_switch) {
                // cache active filter structure and ready FIR pointers
                c_filter_structure_ = requested_structure;
                structure_changed = true;
                for (auto& transition : transitions_) {
                    transition.cancel();
                }
                c_active_fir_ = next_fir;
                c_res_designers_ = next_designers;
                if (c_active_fir_ != nullptr) {
                    // clear stale FIR history before activating
                    c_active_fir_->fir.reset();
                    to_update_correction_indices_ = true;
                    std::fill(res_update_flags_.begin(), res_update_flags_.end(), true);
                }
            }
        }
        if (to_update_status_.check()) {
            // cache total not off indices
            not_off_total_.clear();
            for (size_t i = 0; i < kBandNum; ++i) {
                c_filter_status_[i] = switchFilterStatus(
                    i, filter_status_[i].load(std::memory_order::relaxed), structure_changed);
                if (c_filter_status_[i] != FilterStatus::kOff) {
                    not_off_total_.emplace_back(i);
                }
            }
            to_update_lrms_.signal();
        }
        const auto solo_status_updated = to_update_solo_.check();
        if (solo_status_updated) {
            c_solo_.select(solo_whole_idx_.load(std::memory_order::relaxed));
            if (c_solo_.on) {
                solo_filter_.reset();
                updateSoloFilter<true>(c_solo_.side ? side_filter_paras_[c_solo_.idx] : filter_paras_[c_solo_.idx]);
            }
        }
        const auto solo_gain_reset_requested = to_reset_solo_gain_.check();
        if (solo_status_updated || (solo_gain_reset_requested && !c_solo_.on)) {
            solo_gain_.reset();
        }
        if (to_update_solo_gain_.check()) {
            solo_gain_.setGainDecibels(solo_gain_db_.load(std::memory_order::relaxed));
        }
    }

    FilterStatus Controller::switchFilterStatus(const size_t i, const FilterStatus status,
                                                const bool structure_changed) {
        const auto previous = c_filter_status_[i];
        // after a structure change, the filters of the new structure hold no usable state to fade from
        if (previous == status || !allow_transitions_ || structure_changed) {
            return status;
        }
        // finish the current fade before switching again
        const bool is_fading = transitions_[i].isActive();
        // keep a band that is switched off until it is faded out
        const bool is_leaving = previous == FilterStatus::kOn && status == FilterStatus::kOff;
        if (is_fading || is_leaving) {
            to_update_status_.signal();
            to_update_.signal();
        }
        if (is_fading) {
            return previous;
        }
        if (previous == FilterStatus::kOn) {
            startTransition(i);
        } else if (status == FilterStatus::kOn) {
            transitions_[i].start();
        }
        return is_leaving ? FilterStatus::kBypass : status;
    }

    void Controller::startTransition(const size_t i) {
        auto& transition = transitions_[i];
        const bool is_dynamic = c_dynamic_on_[i];
        if (zldsp::filter::isScaledPass(filter_paras_[i].filter_type)) {
            transition.start(scaled_pass_filters_[i]);
        } else if (c_filter_structure_ == kSVF) {
            transition.start(svf_filters_[i].getFilter(), is_dynamic);
        } else if (c_filter_structure_ == kParallel) {
            transition.start(parallel_filters_[i].getFilter(), is_dynamic);
        } else {
            transition.start(tdf_filters_[i].getFilter(), is_dynamic);
        }
    }

    zldsp::filter::FilterParameters Controller::getFilterParameters(const size_t i) const {
        auto paras = emptys_[i].getParas();
        if (pass_scale_on_[i].load(std::memory_order::relaxed)) {
            if (paras.filter_type == zldsp::filter::kLowPass) {
                paras.filter_type = zldsp::filter::kScaledLowPass;
            } else if (paras.filter_type == zldsp::filter::kHighPass) {
                paras.filter_type = zldsp::filter::kScaledHighPass;
            }
        }
        return paras;
    }

    void Controller::updateFilterParameters(const size_t i) {
        filter_paras_[i] = getFilterParameters(i);
        c_scales_[i] = scales_[i].load(std::memory_order::relaxed);
    }

    void Controller::updateSideFilterParameters(const size_t i) {
        auto& side_para = side_filter_paras_[i];
        side_para = side_emptys_[i].getParas();
        if (zldsp::filter::isPass(side_para.filter_type)) {
            side_para.q = std::sqrt(2.0) * .5;
        }
        dynamic_side_handlers_[i].setTargetGain(side_para.gain);
        side_para.gain = 0.0;
    }

    void Controller::prepareFilters(const bool structure_changed, const bool update_lrms) {
        // update not-off filters
        bool to_update_sgc = update_lrms && c_sgc_on_;
        for (const size_t& i : not_off_total_) {
            // take the flag before reading the parameters to avoid missing a concurrent change
            const bool updated = empty_update_flags_[i].check();
            const auto next_paras = getFilterParameters(i);
            const bool layout_changed = next_paras.filter_type != filter_paras_[i].filter_type
                || next_paras.order != filter_paras_[i].order;
            // a band that is just switched on is still silent and takes its new layout at once
            const bool is_starting = transitions_[i].isStartingFromDry();
            if (updated && layout_changed && !is_starting && allow_transitions_ && !structure_changed
                && c_filter_status_[i] == FilterStatus::kOn) {
                if (transitions_[i].isActive()) {
                    // keep the changes until the current fade is finished
                    empty_update_flags_[i].signal();
                    to_update_.signal();
                    if (update_lrms) {
                        to_update_lrms_.signal();
                    }
                    continue;
                }
                startTransition(i);
            }
            const bool reset = to_reset_band_[i].check();
            const auto previous_mode = c_lrms_[i];
            if (update_lrms) {
                c_lrms_[i] = c_main_mono_ ? kStereo : lrms_[i].load(std::memory_order::relaxed);
            }
            const bool main_mode_changed = c_lrms_[i] != previous_mode;
            const bool reset_main = reset || structure_changed || main_mode_changed;
            if (main_mode_changed && !is_starting) {
                // the previous filter ran on another channel
                transitions_[i].cancel();
            }
            if (updated || reset_main) {
                const auto filter_type = filter_paras_[i].filter_type;
                filter_paras_[i] = next_paras;
                c_scales_[i] = scales_[i].load(std::memory_order::relaxed);
                if (c_sgc_on_) {
                    to_update_sgc = true;
                    sgc_values_[i] = zldsp::filter::getGainCompensation(filter_paras_[i]);
                }
                if (c_solo_.matches(i) && !c_solo_.side) {
                    updateSoloFilter<false>(filter_paras_[i]);
                }
                // if the filter type changes, check whether dynamic should be on
                if (filter_type != filter_paras_[i].filter_type) {
                    prepareOneBandDynamics(i);
                }
                dynamic_side_handlers_[i].setBaseGain(filter_paras_[i].gain);
                if (!c_dynamic_on_[i]) {
                    current_gains_[i].store(filter_paras_[i].gain, std::memory_order::relaxed);
                }
                const bool was_scaled = zldsp::filter::isScaledPass(filter_type);
                const bool is_scaled = zldsp::filter::isScaledPass(filter_paras_[i].filter_type);
                const bool reset_filter = reset_main || was_scaled != is_scaled;
                if (is_scaled) {
                    if (reset_filter) {
                        scaled_pass_filters_[i].setScale<true>(c_scales_[i]);
                        scaled_pass_filters_[i].forceUpdate(filter_paras_[i]);
                        scaled_pass_filters_[i].reset();
                    } else {
                        scaled_pass_filters_[i].setScale(c_scales_[i]);
                        scaled_pass_filters_[i].updateParas(filter_paras_[i]);
                    }
                } else if (c_filter_structure_ == kSVF) {
                    if (reset_filter) {
                        svf_filters_[i].getFilter().forceUpdate(filter_paras_[i]);
                        svf_filters_[i].reset();
                    } else {
                        svf_filters_[i].getFilter().updateParas(filter_paras_[i]);
                    }
                } else if (c_filter_structure_ == kParallel) {
                    if (reset_filter) {
                        parallel_filters_[i].getFilter().forceUpdate(filter_paras_[i]);
                        parallel_filters_[i].reset();
                    } else {
                        parallel_filters_[i].getFilter().updateParas(filter_paras_[i]);
                    }
                } else {
                    if (reset_filter) {
                        tdf_filters_[i].getFilter().forceUpdate(filter_paras_[i]);
                        tdf_filters_[i].reset();
                    } else {
                        tdf_filters_[i].getFilter().updateParas(filter_paras_[i]);
                    }
                }
                res_update_flags_[i] = true;
            }
            if (reset) {
                resetDetector(i);
            }
            if ((reset || main_mode_changed) && c_solo_.matches(i) && !c_solo_.side) {
                solo_filter_.reset();
            }
            if (c_dynamic_on_[i] && (side_empty_update_flags_[i].check() || reset)) {
                updateSideFilterParameters(i);
                const auto& side_para = side_filter_paras_[i];
                if (c_solo_.matches(i) && c_solo_.side) {
                    updateSoloFilter<false>(side_para);
                }
                if (reset) {
                    side_filters_[i].forceUpdate(side_para);
                } else {
                    side_filters_[i].updateParas(side_para);
                }
            }
        }
        if (to_update_sgc) {
            updateSGC();
        }
    }

    void Controller::prepareLRMS() {
        // cache not-off indices and on indices
        for (auto& v : not_off_indices_) {
            v.clear();
        }
        for (const size_t& i : not_off_total_) {
            not_off_indices_[static_cast<size_t>(c_lrms_[i])].emplace_back(i);
        }
        is_lr_on_ = !not_off_indices_[1].empty() || !not_off_indices_[2].empty();
        is_ms_on_ = !not_off_indices_[3].empty() || !not_off_indices_[4].empty();
    }

    void Controller::prepareDynamics() {
        // cache dynamic on flags
        for (size_t i = 0; i < kBandNum; ++i) {
            prepareOneBandDynamics(i);
        }
    }

    void Controller::prepareOneBandDynamics(const size_t i) {
        auto& params = dynamic_parameters_[i];
        if (params.on.load(std::memory_order::relaxed) && zldsp::filter::isGainFilter(filter_paras_[i].filter_type)) {
            // turn on dynamic
            if (c_dynamic_on_[i] != true) {
                c_dynamic_on_[i] = true;
                svf_filters_[i].resetDynamic();
                parallel_filters_[i].resetDynamic();
                tdf_filters_[i].resetDynamic();
                resetDetector(i);
                to_update_correction_indices_ = true;

                updateSideFilterParameters(i);
                side_filters_[i].forceUpdate(side_filter_paras_[i]);
                params.threshold_update.signal();
                params.ar_update.signal();
                params.extra_update.signal();
            }
        } else {
            // turn dynamic off and reset filter gain
            if (c_dynamic_on_[i] != false) {
                c_dynamic_on_[i] = false;
                svf_filters_[i].resetDynamic();
                parallel_filters_[i].resetDynamic();
                tdf_filters_[i].resetDynamic();
                current_gains_[i].store(dynamic_side_handlers_[i].getBaseGain(), std::memory_order::relaxed);
                to_update_correction_indices_ = true;
            }
        }
    }

    Controller::CorrectionIndices::CorrectionIndices() {
        all.reserve(kBandNum);
        for (auto& indices : by_channel) {
            indices.reserve(kBandNum);
        }
    }

    void Controller::CorrectionIndices::rebuild(const ChannelIndices& not_off,
                                                const std::array<FilterStatus, kBandNum>& status,
                                                const std::array<bool, kBandNum>& dynamic_on) {
        all.clear();
        mask = 0;
        for (size_t lr = 0; lr < by_channel.size(); ++lr) {
            auto& indices = by_channel[lr];
            indices.clear();
            for (const auto i : not_off[lr]) {
                if (status[i] == FilterStatus::kOn && !dynamic_on[i]) {
                    all.emplace_back(i);
                    indices.emplace_back(i);
                }
            }
            // pack stereo/l/r/m/s from the highest bit to the lowest
            mask = (mask << 1) | static_cast<size_t>(!indices.empty());
        }
    }

    void Controller::prepareCorrection() {
        if (to_update_correction_indices_) {
            correction_indices_.rebuild(not_off_indices_, c_filter_status_, c_dynamic_on_);
        }
        auto* const calculator = c_active_fir_->calculator.get();
        auto& fir_processor = c_active_fir_->fir;
        auto& designers = *c_res_designers_;

        bool needs_update = to_update_correction_indices_;
        for (const size_t idx : correction_indices_.all) {
            if (res_update_flags_[idx]) {
                const auto& para = filter_paras_[idx];
                if (zldsp::filter::isScaledPass(para.filter_type)) {
                    designers.scaled_tdf.update(para.filter_type, para.order, para.freq,
                                                sample_rate_, para.q, c_scales_[idx]);
                    designers.ideal.setScale(c_scales_[idx]);
                    designers.ideal.forceUpdate(para);
                    calculator->updateScaledPass(idx, designers.scaled_tdf.getCoefficients(),
                                                 designers.ideal.getScaledCoefficients());
                } else {
                    designers.tdf.forceUpdate(para);
                    designers.ideal.forceUpdate(para);
                    calculator->update(idx, designers.tdf, designers.ideal);
                }
                needs_update = true;
                res_update_flags_[idx] = false;
            }
        }

        if (needs_update) {
            fir_processor.updateCorrection(calculator->getCorrectionsReal(),
                                           calculator->getCorrectionsImag(),
                                           calculator->getBandStride(),
                                           correction_indices_.by_channel);
        }
    }

    void Controller::AutoThresholdState::reset() {
        window = {};
        threshold = kInvalidThreshold;
        knee = kMinAutoKnee;
        histogram.reset();
    }

    void Controller::resetDetector(const size_t i) {
        side_filters_[i].reset();
        dynamic_side_handlers_[i].reset();
        relative_powers_[i] = 0.0;
        dynamic_parameters_[i].reset_auto_threshold.signal();
    }

    void Controller::prepareDynamicParameters() {
        is_side_ms_on_ = false;
        for (const size_t& i : not_off_total_) {
            if (!c_dynamic_on_[i]) {
                continue;
            }
            auto& params = dynamic_parameters_[i];
            const auto side_lrms = c_side_mono_ ? kStereo : params.side_lrms.load(std::memory_order::relaxed);
            // clear stale L/R filter history even if the mode stays kStereo
            if (side_layout_changed_ || c_side_lrms_[i] != side_lrms) {
                c_side_lrms_[i] = side_lrms;
                resetDetector(i);
            }
            if (side_lrms == kMid || side_lrms == kSide) {
                is_side_ms_on_ = true;
            }
            const auto reset_auto = params.reset_auto_threshold.check();
            if (params.threshold_update.check() || reset_auto) {
                const auto relative = params.relative.load(std::memory_order::relaxed);
                const auto automatic = params.automatic.load(std::memory_order::relaxed);
                if (!relative) {
                    relative_powers_[i] = 0.0;
                }
                auto& handler = dynamic_side_handlers_[i];
                if (!automatic) {
                    if (!relative) {
                        const auto threshold = params.absolute_threshold.load(std::memory_order::relaxed);
                        handler.setThreshold<false>(threshold);
                    }
                    handler.setKnee(params.knee.load(std::memory_order::relaxed));
                } else {
                    auto& state = auto_threshold_states_[i];
                    if (reset_auto || !c_dynamic_th_auto_[i] || relative != c_dynamic_th_relative_[i]) {
                        state.reset();
                        handler.setThreshold<false>(0.0);
                    }
                    c_knee_scale_[i] = params.knee_scale.load(std::memory_order::relaxed);
                    handler.setKnee(state.knee * c_knee_scale_[i]);
                }
                c_dynamic_th_relative_[i] = relative;
                c_dynamic_th_auto_[i] = automatic;
                c_relative_threshold_[i] = params.relative_threshold.load(std::memory_order::relaxed);
                c_threshold_offset_[i] = params.offset.load(std::memory_order::relaxed);
            }
            if (params.ar_update.check()) {
                auto& follower{dynamic_side_handlers_[i].getFollower()};
                follower.setAttack<false>(params.attack.load(std::memory_order::relaxed));
                follower.setRelease<true>(params.release.load(std::memory_order::relaxed));
            }
            if (params.extra_update.check()) {
                if (params.smooth_update.check()) {
                    auto& follower{dynamic_side_handlers_[i].getFollower()};
                    follower.setSmooth<true>(params.smooth.load(std::memory_order::relaxed));
                }
                if (params.rms_length_update.check()) {
                    auto& handler{dynamic_side_handlers_[i]};
                    handler.setRMSLength(params.rms_length.load(std::memory_order::relaxed));
                }
                if (params.rms_mix_update.check()) {
                    auto& handler{dynamic_side_handlers_[i]};
                    handler.setRMSMix(params.rms_mix.load(std::memory_order::relaxed));
                }
            }
        }
        side_layout_changed_ = false;
    }

    void Controller::prepareOutput() {
        const auto sgc_on = sgc_on_.load(std::memory_order::relaxed);
        if (c_sgc_on_ != sgc_on) {
            c_sgc_on_ = sgc_on;
            if (c_sgc_on_) {
                for (const size_t& band : not_off_total_) {
                    sgc_values_[band] = zldsp::filter::getGainCompensation(filter_paras_[band]);
                }
                updateSGC();
            }
        }
        auto match_state = loudness_match_state_.load(std::memory_order_relaxed);
        if (match_state == LoudnessMatchState::kStarting) {
            loudness_matcher_.reset();
            loudness_match_state_.compare_exchange_strong(match_state, LoudnessMatchState::kOn,
                                                          std::memory_order_release, std::memory_order_relaxed);
        }
        c_loudness_matcher_on_ = match_state != LoudnessMatchState::kOff;
        const auto agc_on = agc_on_.load(std::memory_order::relaxed);
        if (c_agc_on_ != agc_on) {
            c_agc_on_ = agc_on;
            updateOutputGain();
        }
        c_phase_flip_on_ = phase_flip_on_.load(std::memory_order_relaxed);
        c_output_stereo_ = c_main_mono_ ? kStereo : output_stereo_.load(std::memory_order::relaxed);
        if (to_update_makeup_.check()) {
            c_makeup_gain_linear_ = makeup_gain_linear_.load(std::memory_order::relaxed);
            updateOutputGain();
        }
        if (to_update_delay_.check()) {
            const auto delay_second = getRequestedDelaySeconds();
            const bool was_delay_on = c_delay_on_;
            c_delay_on_ = delay_second > 0.0;
            delay_.setDelay(delay_second);
            if (c_delay_on_ && !was_delay_on) {
                delay_.reset();
            }
        }
    }

    template <bool bypass>
    void Controller::process(std::array<double*, 2> main_pointers, std::array<double*, 2> side_pointers,
                             const size_t num_samples) {
        if (!isPrepared()) {
            return;
        }
        prepareBuffer();
        if (c_delay_on_) {
            delay_.process(main_pointers, num_samples);
        }
        // copy pre buffer for FFT processing
        if (bypass || c_editor_on_ || c_match_bypass_on_) {
            zldsp::vector::copy(pre_main_buffer_.channels[0], main_pointers[0], num_samples);
            zldsp::vector::copy(pre_main_buffer_.channels[1], main_pointers[1], num_samples);
        }
        // ignore unavailable solo requests until the editor clears them
        const auto solo_on = c_solo_.on && c_filter_status_[c_solo_.idx] != kOff
            && (!c_solo_.side || c_dynamic_on_[c_solo_.idx]);
        // process main solo here and capture side solo after the side filter
        auto& solo = solo_buffer_.channels;
        if (solo_on && !c_solo_.side) {
            const auto mode = c_lrms_[c_solo_.idx];
            if (mode != kRight) {
                zldsp::vector::copy(solo[0], main_pointers[0], num_samples);
            }
            if (mode != kLeft) {
                zldsp::vector::copy(solo[1], main_pointers[1], num_samples);
            }
            if (mode == kMid || mode == kSide) {
                zldsp::splitter::InplaceMSSplitter<double>::split(solo[0], solo[1], num_samples);
            }
            if (mode == kStereo) {
                solo_filter_.process(solo, num_samples);
            } else {
                const size_t chan = mode == kLeft || mode == kMid ? 0 : 1;
                solo_filter_.process({&solo[chan], 1}, num_samples);
            }
        }
        if (c_loudness_matcher_on_) {
            loudness_matcher_.processPre(main_pointers, num_samples);
        }
        if (c_agc_on_) {
            pre_square_sum_ = 0.0;
            for (size_t chan = 0; chan < 2; chan++) {
                pre_square_sum_ += zldsp::vector::sum_sqr(main_pointers[chan], num_samples);
            }
            pre_square_sum_ /= static_cast<double>(num_samples);
        }
        // keep the L/R input for the analyzer and reuse M/S across bands and passes
        auto& side_ms = side_ms_buffer_.channels;
        if (is_side_ms_on_) {
            zldsp::vector::copy(side_ms[0], side_pointers[0], num_samples);
            zldsp::vector::copy(side_ms[1], side_pointers[1], num_samples);
            zldsp::splitter::InplaceMSSplitter<double>::split(side_ms[0], side_ms[1], num_samples);
        }
        const SideInputs side_inputs{
            side_pointers, std::span{&side_pointers[0], 1}, std::span{&side_pointers[1], 1},
            std::span{&side_ms[0], 1}, std::span{&side_ms[1], 1}
        };
        switch (c_filter_structure_) {
        case kMinimum:
        case kMatched:
        case kMixed:
        case kZero: {
            processDynamic(tdf_filters_, main_pointers, side_inputs, num_samples);
            break;
        }
        case kSVF: {
            processDynamic(svf_filters_, main_pointers, side_inputs, num_samples);
            break;
        }
        case kParallel: {
            processDynamic<std::array<zldsp::filter::DynamicParallel<double, kFilterSize>, kBandNum>, true, true>(
                parallel_filters_, main_pointers, side_inputs, num_samples);
            processDynamic<std::array<zldsp::filter::DynamicParallel<double, kFilterSize>, kBandNum>, true, false>(
                parallel_filters_, main_pointers, side_inputs, num_samples);
            break;
        }
        }
        if (c_sgc_on_) {
            sgc_gain_.process(main_pointers, num_samples);
        }
        if (c_loudness_matcher_on_) {
            loudness_matcher_.processPost(main_pointers, num_samples);
        }
        if (c_agc_on_) {
            double post_square_sum{0.0};
            for (size_t chan = 0; chan < 2; chan++) {
                post_square_sum += zldsp::vector::sum_sqr(main_pointers[chan], num_samples);
            }
            post_square_sum /= static_cast<double>(num_samples);

            constexpr double kMinAGCPower = 1e-12;
            if (std::isfinite(pre_square_sum_) && std::isfinite(post_square_sum)
                && pre_square_sum_ >= kMinAGCPower && post_square_sum >= kMinAGCPower) {
                c_agc_gain_linear_ = std::clamp(
                    std::sqrt(pre_square_sum_) / std::sqrt(post_square_sum), 1e-3, 1e3);
                updateOutputGain();
            }
        }

        output_gain_.process(main_pointers, num_samples);

        if (c_agc_on_) {
            for (size_t chan = 0; chan < 2; chan++) {
                zldsp::vector::clamp(main_pointers[chan], -1.0, 1.0, num_samples);
            }
        }

        if (bypass || c_match_bypass_on_) {
            zldsp::vector::copy(main_pointers[0], pre_main_buffer_.channels[0], num_samples);
            zldsp::vector::copy(main_pointers[1], pre_main_buffer_.channels[1], num_samples);
        }

        if (c_editor_on_) {
            analyzer_sender_.process({pre_main_buffer_.channels, main_pointers, side_pointers}, num_samples);
            if (c_sgc_on_) {
                displayed_gain_.store(sgc_gain_.getCurrentGainLinear() * output_gain_.getCurrentGainLinear());
            } else {
                displayed_gain_.store(output_gain_.getCurrentGainLinear());
            }
        }

        if (solo_on) {
            const auto mode = c_solo_.side ? c_side_lrms_[c_solo_.idx] : c_lrms_[c_solo_.idx];
            if (c_solo_.side && c_main_mono_ && !c_side_mono_) {
                if (mode == kStereo) {
                    processOutputMS<kMid>(solo[0], solo[1], num_samples, 0.5);
                } else {
                    // solo the selected channel directly to keep Right and Side audible in mono
                    const size_t selected = mode == kLeft || mode == kMid ? 0 : 1;
                    zldsp::vector::copy(solo[1 - selected], solo[selected], num_samples);
                }
            } else if (mode != kStereo) {
                const size_t unused = mode == kLeft || mode == kMid ? 1 : 0;
                std::memset(solo[unused], 0, num_samples * sizeof(double));
                if (mode == kMid || mode == kSide) {
                    zldsp::splitter::InplaceMSSplitter<double>::combine(solo[0], solo[1], num_samples);
                }
            }
            if constexpr (!bypass) {
                solo_gain_.process(solo, num_samples);
                zldsp::vector::copy(main_pointers[0], solo[0], num_samples);
                zldsp::vector::copy(main_pointers[1], solo[1], num_samples);
            }
        }

        for (const size_t& i : not_off_total_) {
            transitions_[i].advance(num_samples);
        }

        if (c_active_fir_ != nullptr) {
            processCorrections(c_active_fir_->fir, main_pointers, num_samples,
                               bypass || c_match_bypass_on_ || solo_on);
        }
        // phase flip and output stereo process
        if constexpr (!bypass) {
            const double ms_gain = c_phase_flip_on_ ? -0.5 : 0.5;
            switch (c_output_stereo_) {
            case FilterStereo::kStereo: {
                if (c_phase_flip_on_) {
                    for (size_t chan = 0; chan < 2; ++chan) {
                        zldsp::vector::flip(main_pointers[chan], num_samples);
                    }
                }
                break;
            }
            case FilterStereo::kLeft: {
                if (c_phase_flip_on_) {
                    zldsp::vector::flip(main_pointers[0], num_samples);
                }
                std::memset(main_pointers[1], 0, num_samples * sizeof(double));
                break;
            }
            case FilterStereo::kRight: {
                std::memset(main_pointers[0], 0, num_samples * sizeof(double));
                if (c_phase_flip_on_) {
                    zldsp::vector::flip(main_pointers[1], num_samples);
                }
                break;
            }
            case FilterStereo::kMid: {
                processOutputMS<FilterStereo::kMid>(main_pointers[0], main_pointers[1], num_samples, ms_gain);
                break;
            }
            case FilterStereo::kSide: {
                processOutputMS<FilterStereo::kSide>(main_pointers[0], main_pointers[1], num_samples, ms_gain);
                break;
            }
            }
        }
    }

    template void Controller::process<true>(std::array<double*, 2>, std::array<double*, 2>, size_t);

    template void Controller::process<false>(std::array<double*, 2>, std::array<double*, 2>, size_t);

    void Controller::handleAsyncUpdate() {
        {
            std::scoped_lock lock{prepare_mutex_};
            prepareRequestedFIRLocked();
        }
        publishLatency();
    }

    template <typename DynamicFilterArrayType, bool should_check_parallel, bool should_be_parallel>
    void Controller::processDynamic(DynamicFilterArrayType& dynamic_filters, std::array<double*, 2> main_pointers,
                                    const SideInputs& side_inputs, const size_t num_samples) {
        std::array<double*, 2> dry_pointers = main_pointers;
        if constexpr (should_check_parallel && should_be_parallel) {
            dry_pointers = parallel_dry_.channels;
            zldsp::vector::copy(dry_pointers[0], main_pointers[0], num_samples);
            zldsp::vector::copy(dry_pointers[1], main_pointers[1], num_samples);
        }
        processOneChannelDynamic<DynamicFilterArrayType, should_check_parallel, should_be_parallel>(
            dynamic_filters, 0, dry_pointers, main_pointers, side_inputs, num_samples);
        if (is_lr_on_) {
            processOneChannelDynamic<DynamicFilterArrayType, should_check_parallel, should_be_parallel>(
                dynamic_filters, 1, {&dry_pointers[0], 1}, {&main_pointers[0], 1}, side_inputs, num_samples);
            processOneChannelDynamic<DynamicFilterArrayType, should_check_parallel, should_be_parallel>(
                dynamic_filters, 2, {&dry_pointers[1], 1}, {&main_pointers[1], 1}, side_inputs, num_samples);
        }
        if (is_ms_on_) {
            if constexpr (should_check_parallel && should_be_parallel) {
                zldsp::splitter::InplaceMSSplitter<double>::split(dry_pointers[0], dry_pointers[1], num_samples);
            }
            zldsp::splitter::InplaceMSSplitter<double>::split(main_pointers[0], main_pointers[1], num_samples);

            processOneChannelDynamic<DynamicFilterArrayType, should_check_parallel, should_be_parallel>(
                dynamic_filters, 3, {&dry_pointers[0], 1}, {&main_pointers[0], 1}, side_inputs, num_samples);
            processOneChannelDynamic<DynamicFilterArrayType, should_check_parallel, should_be_parallel>(
                dynamic_filters, 4, {&dry_pointers[1], 1}, {&main_pointers[1], 1}, side_inputs, num_samples);

            zldsp::splitter::InplaceMSSplitter<double>::combine(main_pointers[0], main_pointers[1], num_samples);
        }
    }

    template <typename DynamicFilterArrayType, bool should_check_parallel, bool should_be_parallel>
    void Controller::processOneChannelDynamic(DynamicFilterArrayType& dynamic_filters, const size_t lrms_idx,
                                              const std::span<double*> dry_pointers,
                                              const std::span<double*> main_pointers,
                                              const SideInputs& side_inputs, const size_t num_samples) {
        constexpr bool kIsParallel = should_check_parallel && should_be_parallel;
        for (const size_t& i : not_off_indices_[lrms_idx]) {
            const auto process_band = [&] {
                if constexpr (should_check_parallel) {
                    const bool is_parallel = !zldsp::filter::isScaledPass(filter_paras_[i].filter_type)
                        && dynamic_filters[i].getShouldBeParallel();
                    if (is_parallel != should_be_parallel) {
                        return;
                    }
                }
                const auto side_pointers = side_inputs[c_side_lrms_[i]];
                if (c_filter_status_[i] == kBypass) {
                    if (c_dynamic_on_[i]) {
                        const auto& params = dynamic_parameters_[i];
                        if (params.bypass.load(std::memory_order::relaxed)) {
                            processOneBandDynamic<true, true, true, kIsParallel>(
                                dynamic_filters, i, dry_pointers, main_pointers, side_pointers, num_samples);
                        } else {
                            processOneBandDynamic<true, true, false, kIsParallel>(
                                dynamic_filters, i, dry_pointers, main_pointers, side_pointers, num_samples);
                        }
                    } else {
                        processOneBandDynamic<true, false, false, kIsParallel>(
                            dynamic_filters, i, dry_pointers, main_pointers, {}, num_samples);
                    }
                } else {
                    if (c_dynamic_on_[i]) {
                        const auto& params = dynamic_parameters_[i];
                        if (params.bypass.load(std::memory_order::relaxed)) {
                            processOneBandDynamic<false, true, true, kIsParallel>(
                                dynamic_filters, i, dry_pointers, main_pointers, side_pointers, num_samples);
                        } else {
                            processOneBandDynamic<false, true, false, kIsParallel>(
                                dynamic_filters, i, dry_pointers, main_pointers, side_pointers, num_samples);
                        }
                    } else {
                        processOneBandDynamic<false, false, false, kIsParallel>(
                            dynamic_filters, i, dry_pointers, main_pointers, {}, num_samples);
                    }
                }
            };
            if (transitions_[i].isActive()) {
                processTransition<kIsParallel>(i, dry_pointers, main_pointers, num_samples, process_band);
            } else {
                process_band();
            }
        }
    }

    template <bool is_parallel, typename ProcessBand>
    void Controller::processTransition(const size_t i, const std::span<double*> dry_pointers,
                                       const std::span<double*> main_pointers, const size_t num_samples,
                                       ProcessBand&& process_band) {
        auto& transition = transitions_[i];
        const auto input = std::span{transition_input_.channels}.first(main_pointers.size());
        const auto previous = std::span{transition_previous_.channels}.first(main_pointers.size());
        for (size_t chan = 0; chan < main_pointers.size(); ++chan) {
            zldsp::vector::copy(input[chan], main_pointers[chan], num_samples);
        }
        bool has_previous = false;
        if (transition.isParallel() == is_parallel) {
            const auto source = is_parallel ? dry_pointers : main_pointers;
            for (size_t chan = 0; chan < main_pointers.size(); ++chan) {
                zldsp::vector::copy(previous[chan], source[chan], num_samples);
            }
            has_previous = transition.processPrevious(previous, num_samples);
            if (has_previous && !is_parallel) {
                for (size_t chan = 0; chan < main_pointers.size(); ++chan) {
                    zldsp::vector::sub(previous[chan], input[chan], num_samples);
                }
            }
        }
        process_band();
        for (size_t chan = 0; chan < main_pointers.size(); ++chan) {
            transition.mix(main_pointers[chan], input[chan], has_previous ? previous[chan] : nullptr, num_samples);
        }
    }

    double Controller::updateRelativeLevel(const size_t i, const double block_power, const size_t num_samples) {
        constexpr double kTimeSeconds = 0.1;
        const auto input = std::isfinite(block_power) ? block_power : 0.0;
        auto& power = relative_powers_[i];
        // start from the first valid block after reset or silence
        const auto floor = c_dynamic_th_auto_[i] ? kMinAutoPower : kMinRelativePower;
        const auto previous = power > floor ? power : input;
        const auto decay = std::exp(-static_cast<double>(num_samples) / (kTimeSeconds * sample_rate_));
        power = previous * decay + input * (1.0 - decay);
        // use the midpoint for this block and keep the end power for the next one
        return zldsp::chore::squareGainToDecibels(std::max(0.5 * (previous + power), kMinRelativePower));
    }

    double Controller::AutoThresholdState::Window::getLevel(const bool relative) const {
        if (num_samples == 0) {
            return kInvalidThreshold;
        }
        const auto count = static_cast<double>(num_samples);
        const auto side = zldsp::chore::squareGainToDecibels(side_sum_sqr / count);
        const auto total = relative ? zldsp::chore::squareGainToDecibels(total_sum_sqr / count) : 0.0;
        // avoid rounding errors at 1 dB bin boundaries and silence gates
        const auto snap = [](const double db) {
            const auto edge = std::round(db);
            return std::abs(db - edge) < 1.0e-9 ? edge : db;
        };
        const auto level = snap(side - total);
        if (!std::isfinite(level) || snap(side) <= -120.0 || snap(total) <= kMinAutoDB || level <= kMinAutoDB) {
            return kInvalidThreshold;
        }
        return std::min(level, 0.0);
    }

    void Controller::processAutoThreshold(const size_t i, const std::span<double*> side_pointers, const size_t num_samples) {
        auto& state = auto_threshold_states_[i];
        auto& window = state.window;
        const bool relative = c_dynamic_th_relative_[i];
        double block_sum_sqr = 0.0;
        bool updated = false;
        for (size_t start = 0; start < num_samples;) {
            const auto count = std::min(num_samples - start, auto_window_samples_ - window.num_samples);
            for (size_t chan = 0; chan < side_pointers.size(); ++chan) {
                window.side_sum_sqr += zldsp::vector::sum_sqr(side_buffer_.channels[chan] + start, count);
                if (relative) {
                    const auto total = zldsp::vector::sum_sqr(side_pointers[chan] + start, count);
                    window.total_sum_sqr += total;
                    block_sum_sqr += total;
                }
            }
            start += count;
            window.num_samples += count;
            if (window.num_samples == auto_window_samples_) {
                const auto level = window.getLevel(relative);
                window = {};
                if (std::isfinite(level)) {
                    state.histogram.push(level);
                    updated = true;
                }
            }
        }

        if (updated) {
            std::array percentiles{0.1, 0.5, 0.9};
            std::array<double, 3> targets{}, results{};
            state.histogram.getPercentiles(percentiles, targets, results);
            state.threshold = results[1];
            state.knee = std::clamp(0.5 * (results[2] - results[0]), kMinAutoKnee,
                                    static_cast<double>(PKneeW::kRange.end));
        }

        double total = 0.0;
        if (relative) {
            const auto power = block_sum_sqr / static_cast<double>(num_samples);
            total = updateRelativeLevel(i, power, num_samples);
            if (!std::isfinite(power) || power <= kMinAutoPower) {
                return;
            }
        }
        // use the partial window for auto-threshold until the first valid window
        const auto level = std::isfinite(state.threshold) ? state.threshold : window.getLevel(relative);
        if (!std::isfinite(level)) {
            return;
        }
        // apply the offset before adding the broadband reference
        const auto threshold = std::clamp(level + c_threshold_offset_[i], kMinAutoDB, 0.0) + total;
        dynamic_side_handlers_[i].setKnee<false>(state.knee * c_knee_scale_[i]);
        dynamic_side_handlers_[i].setThreshold(threshold);
    }

    template <bool bypass, bool dynamic_on, bool dynamic_bypass, bool is_parallel, typename DynamicFilterArrayType>
    void Controller::processOneBandDynamic(DynamicFilterArrayType& dynamic_filters, const size_t i,
                                           [[maybe_unused]] const std::span<double*> dry_pointers,
                                           const std::span<double*> main_pointers,
                                           const std::span<double*> side_pointers,
                                           const size_t num_samples) {
        const auto side_copy = std::span{side_buffer_.channels}.first(side_pointers.size());
        if constexpr (dynamic_on) {
            // copy side buffer
            for (size_t chan = 0; chan < side_pointers.size(); ++chan) {
                zldsp::vector::copy(side_copy[chan], side_pointers[chan], num_samples);
            }
            // process side filter
            side_filters_[i].process(side_copy, num_samples);
            // copy side buffer to solo buffer if needed
            if (c_solo_.matches(i) && c_solo_.side) {
                auto& solo = solo_buffer_.channels;
                const auto mode = c_side_lrms_[i];
                if (mode == kStereo) {
                    zldsp::vector::copy(solo[0], side_copy[0], num_samples);
                    zldsp::vector::copy(solo[1], side_copy[1], num_samples);
                } else {
                    const size_t chan = mode == kLeft || mode == kMid ? 0 : 1;
                    zldsp::vector::copy(solo[chan], side_copy[0], num_samples);
                }
            }
            if (c_dynamic_th_auto_[i]) {
                processAutoThreshold(i, side_pointers, num_samples);
            } else if (c_dynamic_th_relative_[i]) {
                const auto total = updateRelativeLevel(i, getBlockPower(side_pointers, num_samples), num_samples);
                dynamic_side_handlers_[i].setThreshold(total + c_relative_threshold_[i]);
            } else if (c_editor_on_) {
                const auto level = zldsp::chore::squareGainToDecibels(getBlockPower(side_copy, num_samples));
                dynamic_side_loudness_display_[i].store(level, std::memory_order::relaxed);
            }
        }
        // process the actual filter
        if constexpr (is_parallel) {
            dynamic_filters[i].template processParallel<bypass, dynamic_on, dynamic_bypass>(
                dry_pointers, main_pointers, parallel_scratch_.channels, side_copy, num_samples);
        } else {
            if constexpr (!dynamic_on) {
                if (zldsp::filter::isScaledPass(filter_paras_[i].filter_type)) {
                    scaled_pass_filters_[i].template process<bypass>(main_pointers, num_samples);
                    return;
                }
            }
            dynamic_filters[i].template processDynamic<bypass, dynamic_on, dynamic_bypass>(
                main_pointers, side_copy, num_samples);
        }
        if constexpr (dynamic_on) {
            if constexpr (dynamic_bypass) {
                current_gains_[i].store(dynamic_side_handlers_[i].getBaseGain(), std::memory_order::relaxed);
            } else {
                current_gains_[i].store(dynamic_side_handlers_[i].getCurrentGain(), std::memory_order::relaxed);
            }
        }
    }

    void Controller::processCorrections(StereoFIRProcessor<double>& processor, std::span<double*> main_pointers,
                                        size_t num_samples, bool bypass) {
        auto dispatch = [&]<size_t... Is>(std::index_sequence<Is...>) {
            using FuncType = void (*)(StereoFIRProcessor<double>&, std::span<double*>, size_t, bool);
            static constexpr FuncType table[] = {
                [](StereoFIRProcessor<double>& p, std::span<double*> m, size_t n, bool b) {
                    p.template process<(Is & 16) != 0, (Is & 8) != 0, (Is & 4) != 0, (Is & 2) != 0, (Is & 1) != 0>(m, n, b);
                }...
            };
            table[correction_indices_.mask](processor, main_pointers, num_samples, bypass);
        };
        dispatch(std::make_index_sequence<32>{});
    }

    template <bool force>
    void Controller::updateSoloFilter(zldsp::filter::FilterParameters paras) {
        switch (paras.filter_type) {
        case zldsp::filter::kPeak:
        case zldsp::filter::kNotch:
        case zldsp::filter::kBandPass: {
            paras.filter_type = zldsp::filter::kBandPass;
            break;
        }
        case zldsp::filter::kAllPass: {
            if (paras.order == 1) {
                paras.q = std::sqrt(2.0) * 0.5;
            }
            paras.order = 2;
            paras.filter_type = zldsp::filter::kBandPass;
            break;
        }
        case zldsp::filter::kTiltShelf:
        case zldsp::filter::kFlatTilt:
        case zldsp::filter::kFlatGain: {
            paras.order = 2;
            paras.gain = 0.0;
            paras.filter_type = zldsp::filter::kFlatGain;
            break;
        }
        case zldsp::filter::kLowShelf:
        case zldsp::filter::kScaledHighPass:
        case zldsp::filter::kHighPass: {
            paras.q = std::sqrt(2.0) * 0.5;
            paras.filter_type = c_solo_.side ? zldsp::filter::kHighPass : zldsp::filter::kLowPass;
            break;
        }
        case zldsp::filter::kHighShelf:
        case zldsp::filter::kScaledLowPass:
        case zldsp::filter::kLowPass: {
            paras.q = std::sqrt(2.0) * 0.5;
            paras.filter_type = c_solo_.side ? zldsp::filter::kLowPass : zldsp::filter::kHighPass;
            break;
        }
        }
        if constexpr (force) {
            solo_filter_.forceUpdate(paras);
        } else {
            solo_filter_.updateParas(paras);
        }
    }

    void Controller::updateSGC() {
        double sgc_gain_db{0.0};
        for (const size_t& band : not_off_total_) {
            if (c_filter_status_[band] == kOn) {
                switch (c_lrms_[band]) {
                case kStereo: {
                    sgc_gain_db += sgc_values_[band];
                    break;
                }
                case kLeft:
                case kRight: {
                    sgc_gain_db += 0.5 * sgc_values_[band];
                    break;
                }
                case kMid: {
                    sgc_gain_db += 0.9 * sgc_values_[band];
                    break;
                }
                case kSide: {
                    sgc_gain_db += 0.1 * sgc_values_[band];
                    break;
                }
                }
            }
        }
        c_sgc_gain_linear_ = zldsp::chore::decibelsToGain(sgc_gain_db);
        sgc_gain_.setGainLinear(c_sgc_gain_linear_);
    }

    void Controller::updateOutputGain() {
        double total = c_makeup_gain_linear_;
        if (c_agc_on_) {
            total *= c_agc_gain_linear_;
        }
        output_gain_.setGainLinear(std::clamp(total, 1e-3, 1e3));
    }
}
