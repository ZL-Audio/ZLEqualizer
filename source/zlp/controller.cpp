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
        correction_on_total_.reserve(kBandNum);
        for (auto& v : correction_on_indices_) {
            v.reserve(kBandNum);
        }
        for (auto& f : side_emptys_) {
            f.setFilterType(zldsp::filter::kBandPass);
        }
    }

    Controller::~Controller() {
        cancelPendingUpdate();
    }

    void Controller::publishLatency() {
        std::scoped_lock lock{latency_mutex_};
        const int target_latency = correction_latency_.load(std::memory_order::acquire)
            + delay_latency_.load(std::memory_order::acquire);
        if (p_ref_.getLatencySamples() != target_latency) {
            p_ref_.setLatencySamples(target_latency);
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

    bool Controller::ensureFIRReadyLocked(const FilterStructure structure) {
        if (prepared_sample_rate_ <= 0.0 || !isFIRStructure(structure)) {
            return false;
        }
        const auto slot = firModeIndex(structure);
        bool built_any = false;
        if (owned_res_designers_ == nullptr) {
            owned_res_designers_ = std::make_unique<FIRDesigners>();
            owned_res_designers_->prepare(prepared_sample_rate_);
            ready_res_designers_.store(owned_res_designers_.get(), std::memory_order::release);
            built_any = true;
        }
        if (owned_fir_engines_[slot] == nullptr) {
            owned_fir_engines_[slot] = createFIREngine(slot, prepared_sample_rate_);
            ready_fir_engines_[slot].store(owned_fir_engines_[slot].get(), std::memory_order::release);
            built_any = true;
        }
        return built_any;
    }

    void Controller::preparePendingFIR() {
        bool built_any = false;
        {
            std::scoped_lock lock{fir_mutex_};
            built_any = ensureFIRReadyLocked(filter_structure_.load(std::memory_order::relaxed));
        }
        if (built_any) {
            to_update_.signal();
        }
    }

    void Controller::preparePendingFIRForStoppedRestore() {
        bool built_any = false;
        bool should_publish = false;
        {
            std::scoped_lock lock{fir_mutex_};
            if (prepared_sample_rate_ > 0.0) {
                const auto requested = filter_structure_.load(std::memory_order::relaxed);
                built_any = ensureFIRReadyLocked(requested);

                int restored_correction_latency = 0;
                if (isFIRStructure(requested)) {
                    const auto slot = firModeIndex(requested);
                    if (auto* const engine = owned_fir_engines_[slot].get()) {
                        restored_correction_latency = engine->fir.getLatency();
                    }
                }
                const auto delay_second = delay_second_.load(std::memory_order::relaxed);
                const int restored_delay_latency = (std::abs(delay_second) > 1e-6)
                    ? static_cast<int>(std::round(delay_second * prepared_sample_rate_))
                    : 0;

                correction_latency_.store(restored_correction_latency, std::memory_order::release);
                delay_latency_.store(restored_delay_latency, std::memory_order::release);
                should_publish = true;
            }
        }
        if (built_any) {
            to_update_.signal();
        }
        if (should_publish) {
            publishLatency();
        }
    }

    void Controller::prepare(const double sample_rate, const size_t max_num_samples) {
        sample_rate_ = sample_rate;
        c_filter_structure_ = kMinimum;
        c_correction_enabled_ = false;
        c_active_fir_ = nullptr;
        c_res_designers_ = nullptr;

        side_buffers[0].resize(max_num_samples);
        side_buffers[1].resize(max_num_samples);
        side_copy_pointers_.reserve(2);
        for (size_t chan = 0; chan < 2; ++chan) {
            parallel_dry_buffers_[chan].resize(max_num_samples);
            parallel_dry_pointers_[chan] = parallel_dry_buffers_[chan].data();
            parallel_scratch_buffers_[chan].resize(max_num_samples);
            parallel_scratch_pointers_[chan] = parallel_scratch_buffers_[chan].data();
        }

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
                tdf_filters_[i].getFilter().updateParas(filter_paras_[i]);
                svf_filters_[i].getFilter().updateParas(filter_paras_[i]);
                parallel_filters_[i].getFilter().updateParas(filter_paras_[i]);
            }
            side_filters_[i].prepare(sample_rate, 2, max_num_samples);
            side_filters_[i].updateParas(side_filter_paras_[i]);
        }

        hist_unit_decay_ = std::pow(0.9, 1.0 / sample_rate);
        slow_hist_unit_decay_ = std::pow(0.99, 1.0 / sample_rate);

        for (size_t chan = 0; chan < 2; ++chan) {
            pre_main_buffers_[chan].resize(max_num_samples);
            pre_main_pointers_[chan] = pre_main_buffers_[chan].data();
        }
        analyzer_sender_.prepare(sample_rate, max_num_samples, {2, 2, 2}, 0.1);
        analyzer_sender_.setON(0, true);
        analyzer_sender_.setON(1, true);
        analyzer_sender_.setON(2, true);

        for (size_t chan = 0; chan < 2; ++chan) {
            solo_buffers_[chan].resize(max_num_samples);
            solo_pointers_[chan] = solo_buffers_[chan].data();
        }
        solo_filter_.prepare(sample_rate, 2, max_num_samples);
        solo_gain_.prepare(sample_rate, max_num_samples, 0.5);
        if (c_solo_side_) {
            updateSoloFilter<true>(side_filter_paras_[c_solo_idx_]);
        } else {
            updateSoloFilter<true>(filter_paras_[c_solo_idx_]);
        }

        loudness_matcher_.prepare(sample_rate, 2);
        sgc_gain_.prepare(sample_rate, max_num_samples, 0.5);
        output_gain_.prepare(sample_rate, max_num_samples, 0.5);

        delay_.prepare(sample_rate, max_num_samples, 2, 0.021);
        const auto delay_second = delay_second_.load(std::memory_order::relaxed);
        c_delay_on_ = std::abs(delay_second) > 1e-6;
        delay_.setDelay(c_delay_on_ ? delay_second : 0.0);

        {
            std::scoped_lock lock{fir_mutex_};
            const bool sample_rate_changed = (prepared_sample_rate_ <= 0.0)
                || std::not_equal_to<double>{}(prepared_sample_rate_, sample_rate);
            if (sample_rate_changed) {
                prepared_sample_rate_ = sample_rate;
                ready_res_designers_.store(nullptr, std::memory_order::release);
                for (auto& ready : ready_fir_engines_) {
                    ready.store(nullptr, std::memory_order::release);
                }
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

            const auto requested = filter_structure_.load(std::memory_order::relaxed);
            ensureFIRReadyLocked(requested);

            int initial_correction_latency = 0;
            if (isFIRStructure(requested)) {
                const auto slot = firModeIndex(requested);
                if (auto* const engine = owned_fir_engines_[slot].get()) {
                    initial_correction_latency = engine->fir.getLatency();
                }
            }
            const auto current_delay_second = delay_second_.load(std::memory_order::relaxed);
            const int init_delay_latency = (std::abs(current_delay_second) > 1e-6)
                ? static_cast<int>(std::round(current_delay_second * sample_rate))
                : 0;
            correction_latency_.store(initial_correction_latency, std::memory_order::release);
            delay_latency_.store(init_delay_latency, std::memory_order::release);
        }
        publishLatency();

        to_update_delay_.signal();
        to_update_output_.signal();
        to_update_.signal();
    }

    void Controller::prepareBuffer() {
        if (!to_update_.check()) {
            return;
        }
        if (to_update_ui_.check()) {
            prepareUIStatus();
        }
        prepareStatus();
        if (to_update_dynamic_.check()) {
            prepareDynamics();
        }
        if (to_update_lrms_.check()) {
            prepareLRMS();
            to_update_correction_indices_ = true;
            if (c_sgc_on_) {
                updateSGC();
            }
        }
        prepareFilters();
        if (c_correction_enabled_) {
            if (to_update_correction_indices_) {
                prepareCorrectionIndices();
            }
            prepareCorrection();
        }
        prepareDynamicParameters();
        if (to_update_output_.check()) {
            prepareOutput();
        }
    }

    void Controller::prepareUIStatus() {
        c_editor_on_ = editor_on_.load(std::memory_order::relaxed);
        c_match_bypass_on_ = match_bypass_on_.load(std::memory_order::relaxed);
    }

    void Controller::prepareStatus() {
        const auto requested_structure = filter_structure_.load(std::memory_order::relaxed);
        to_update_correction_indices_ = false;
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
                }
            }
            if (can_switch) {
                // cache active filter structure and ready FIR pointers
                c_filter_structure_ = requested_structure;
                c_active_fir_ = next_fir;
                c_res_designers_ = next_designers;
                c_correction_enabled_ = (c_active_fir_ != nullptr);
                if (c_correction_enabled_) {
                    // clear stale FIR history before activating; latency is synced in prepareCorrectionIndices
                    c_active_fir_->fir.reset();
                    to_update_correction_indices_ = true;
                    std::fill(res_update_flags_.begin(), res_update_flags_.end(), true);
                } else if (correction_latency_.exchange(0, std::memory_order::acq_rel) != 0) {
                    // is zero latency, update latency
                    triggerAsyncUpdate();
                }
                // force update all filters
                for (size_t i = 0; i < kBandNum; ++i) {
                    empty_update_flags_[i].signal();
                }
                // force reset all filters
                for (size_t i = 0; i < kBandNum; ++i) {
                    tdf_filters_[i].reset();
                    svf_filters_[i].reset();
                    parallel_filters_[i].reset();
                    scaled_pass_filters_[i].reset();
                }
                // update lr/ms on flags as they might be changed by corrections
                is_lr_on_ = !not_off_indices_[1].empty() || !not_off_indices_[2].empty();
                is_ms_on_ = !not_off_indices_[3].empty() || !not_off_indices_[4].empty();
                to_update_correction_indices_ = true;
            }
        }
        if (!c_correction_enabled_ && correction_latency_.exchange(0, std::memory_order::acq_rel) != 0) {
            triggerAsyncUpdate();
        }
        if (to_update_status_.check()) {
            // cache total not off indices
            not_off_total_.clear();
            for (size_t i = 0; i < kBandNum; ++i) {
                c_filter_status_[i] = filter_status_[i].load(std::memory_order::relaxed);
                if (c_filter_status_[i] != FilterStatus::kOff) {
                    not_off_total_.emplace_back(i);
                }
            }
            to_update_lrms_.signal();
        }
        const auto solo_status_updated = to_update_solo_.check();
        if (solo_status_updated) {
            // update solo status
            const auto solo_whole_idx = solo_whole_idx_.load(std::memory_order::relaxed);
            if (solo_whole_idx == 2 * kBandNum) {
                c_solo_on_ = false;
            } else {
                c_solo_on_ = true;
                solo_filter_.reset();
                if (solo_whole_idx < kBandNum) {
                    c_solo_idx_ = solo_whole_idx;
                    c_solo_side_ = false;
                    updateSoloFilter<true>(filter_paras_[c_solo_idx_]);
                } else {
                    c_solo_idx_ = solo_whole_idx - kBandNum;
                    c_solo_side_ = true;
                    updateSoloFilter<true>(side_filter_paras_[c_solo_idx_]);
                }
            }
        }
        const auto solo_gain_reset_requested = to_reset_solo_gain_.check();
        if (solo_status_updated || (solo_gain_reset_requested && !c_solo_on_)) {
            solo_gain_.reset();
        }
        if (to_update_solo_gain_.check()) {
            solo_gain_.setGainDecibels(solo_gain_db_.load(std::memory_order::relaxed));
        }
    }

    void Controller::updateFilterParameters(const size_t i) {
        filter_paras_[i] = emptys_[i].getParas();
        c_scales_[i] = scales_[i].load(std::memory_order::relaxed);
        if (pass_scale_on_[i].load(std::memory_order::relaxed)) {
            auto& filter_type = filter_paras_[i].filter_type;
            if (filter_type == zldsp::filter::kLowPass) {
                filter_type = zldsp::filter::kScaledLowPass;
            } else if (filter_type == zldsp::filter::kHighPass) {
                filter_type = zldsp::filter::kScaledHighPass;
            }
        }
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

    void Controller::prepareFilters() {
        // update not-off filters
        bool to_update_sgc{false};
        for (const size_t& i : not_off_total_) {
            const bool reset = to_reset_band_[i].check();
            if (empty_update_flags_[i].check() || reset) {
                const auto filter_type = filter_paras_[i].filter_type;
                updateFilterParameters(i);
                if (c_sgc_on_) {
                    to_update_sgc = true;
                    sgc_values_[i] = zldsp::filter::getGainCompensation(filter_paras_[i]);
                }
                if (c_solo_on_ && !c_solo_side_ && c_solo_idx_ == i) {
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
                const bool reset_filter = reset || was_scaled != is_scaled;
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
                side_filters_[i].reset();
                dynamic_side_handlers_[i].reset();
                if (c_dynamic_th_learn_[i]) {
                    c_dynamic_th_learn_[i] = false;
                    dynamic_th_update_[i].signal();
                }
                if (c_solo_on_ && c_solo_idx_ == i) {
                    solo_filter_.reset();
                }
            }
            if (c_dynamic_on_[i] && (side_empty_update_flags_[i].check() || reset)) {
                updateSideFilterParameters(i);
                const auto& side_para = side_filter_paras_[i];
                if (c_solo_on_ && c_solo_side_ && c_solo_idx_ == i) {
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
            const auto lr = lrms_[i].load(std::memory_order::relaxed);
            if (c_lrms_[i] != lr) {
                to_reset_band_[i].signal();
            }
            c_lrms_[i] = lr;
            not_off_indices_[static_cast<size_t>(lr)].emplace_back(i);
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
        if (dynamic_on_[i].load(std::memory_order::relaxed) && (
            filter_paras_[i].filter_type == zldsp::filter::kPeak ||
            filter_paras_[i].filter_type == zldsp::filter::kLowShelf ||
            filter_paras_[i].filter_type == zldsp::filter::kHighShelf ||
            filter_paras_[i].filter_type == zldsp::filter::kTiltShelf ||
            filter_paras_[i].filter_type == zldsp::filter::kFlatTilt ||
            filter_paras_[i].filter_type == zldsp::filter::kFlatGain)) {
            // turn on dynamic
            if (c_dynamic_on_[i] != true) {
                c_dynamic_on_[i] = true;
                svf_filters_[i].resetDynamic();
                parallel_filters_[i].resetDynamic();
                tdf_filters_[i].resetDynamic();
                side_filters_[i].reset();
                to_update_correction_indices_ = true;

                side_empty_update_flags_[i].signal();
                dynamic_th_update_[i].signal();
                dynamic_ar_update_[i].signal();
                dynamic_extra_update_[i].signal();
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

    void Controller::prepareCorrectionIndices() {
        correction_on_total_.clear();
        for (size_t lr = 0; lr < 5; ++lr) {
            correction_on_indices_[lr].clear();
            for (const size_t& i : not_off_indices_[lr]) {
                if (c_filter_status_[i] == FilterStatus::kOn && !c_dynamic_on_[i]) {
                    correction_on_total_.emplace_back(i);
                    correction_on_indices_[lr].emplace_back(i);
                }
            }
        }
        is_lr_on_ = !not_off_indices_[1].empty() || !not_off_indices_[2].empty() || !correction_on_indices_[1].empty()
            || !correction_on_indices_[2].empty();
        is_ms_on_ = !not_off_indices_[3].empty() || !not_off_indices_[4].empty() || !correction_on_indices_[3].empty()
            || !correction_on_indices_[4].empty();

        correction_mask_ = (!correction_on_indices_[0].empty() ? 16 : 0) |
                           (!correction_on_indices_[1].empty() ? 8 : 0) |
                           (!correction_on_indices_[2].empty() ? 4 : 0) |
                           (!correction_on_indices_[3].empty() ? 2 : 0) |
                           (!correction_on_indices_[4].empty() ? 1 : 0);

        // get the latency for the active correction
        const int unit_latency = (c_active_fir_ != nullptr) ? c_active_fir_->fir.getLatency() : 0;
        // latency is constant once correction is enabled
        if (correction_latency_.exchange(unit_latency, std::memory_order::acq_rel) != unit_latency) {
            triggerAsyncUpdate();
        }
        force_update_correction_ = true;
    }

    void Controller::prepareCorrection() {
        if (c_active_fir_ == nullptr || c_res_designers_ == nullptr) {
            return;
        }
        auto* const calculator = c_active_fir_->calculator.get();
        auto& fir_processor = c_active_fir_->fir;
        auto& designers = *c_res_designers_;

        bool needs_update = force_update_correction_;
        force_update_correction_ = false;
        for (const size_t idx : correction_on_total_) {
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
                                           correction_on_indices_);
        }
    }

    void Controller::prepareDynamicParameters() {
        for (const size_t& i : not_off_total_) {
            if (!dynamic_on_[i]) {
                continue;
            }
            if (dynamic_th_update_[i].check()) {
                if (c_dynamic_th_relative_[i] != dynamic_th_relative_[i].load(std::memory_order::relaxed)) {
                    c_dynamic_th_relative_[i] = dynamic_th_relative_[i].load(std::memory_order::relaxed);
                    if (c_dynamic_th_learn_[i]) {
                        histograms_[i].reset();
                        slow_histograms_[i].reset();
                        learned_thresholds_[i].store(kUnlearnedThreshold, std::memory_order::relaxed);
                    }
                }
                if (c_dynamic_th_learn_[i] != dynamic_th_learn_[i].load(std::memory_order::relaxed)) {
                    c_dynamic_th_learn_[i] = dynamic_th_learn_[i].load(std::memory_order::relaxed);
                    if (c_dynamic_th_learn_[i]) {
                        histograms_[i].reset();
                        slow_histograms_[i].reset();
                        learned_thresholds_[i].store(kUnlearnedThreshold, std::memory_order::relaxed);
                    }
                }
                if (c_dynamic_th_learn_[i]) {
                    c_dynamic_threshold_[i] = dynamic_threshold_[i].load(std::memory_order::relaxed) + 40.0;
                } else {
                    c_dynamic_threshold_[i] = dynamic_threshold_[i].load(std::memory_order::relaxed);
                    dynamic_side_handlers_[i].setThreshold<false>(c_dynamic_threshold_[i]);
                }
                dynamic_side_handlers_[i].setKnee(dynamic_knee_[i].load(std::memory_order::relaxed));
            }
            if (dynamic_ar_update_[i].check()) {
                auto& follower{dynamic_side_handlers_[i].getFollower()};
                follower.setAttack<false>(dynamic_attack_[i].load(std::memory_order::relaxed));
                follower.setRelease<true>(dynamic_release_[i].load(std::memory_order::relaxed));
            }
            if (dynamic_extra_update_[i].check()) {
                if (dynamic_smooth_update_[i].check()) {
                    auto& follower{dynamic_side_handlers_[i].getFollower()};
                    follower.setSmooth<true>(dynamic_smooth_[i].load(std::memory_order::relaxed));
                }
                if (dynamic_rms_length_update_[i].check()) {
                    auto& handler{dynamic_side_handlers_[i]};
                    handler.setRMSLength(dynamic_rms_length_[i].load(std::memory_order::relaxed));
                }
                if (dynamic_rms_mix_update_[i].check()) {
                    auto& handler{dynamic_side_handlers_[i]};
                    handler.setRMSMix(dynamic_rms_mix_[i].load(std::memory_order::relaxed));
                }
            }
        }
    }

    void Controller::prepareOutput() {
        const auto sgc_on = sgc_on_.load(std::memory_order::relaxed);
        if (c_sgc_on_ != sgc_on) {
            c_sgc_on_ = sgc_on;
            if (c_sgc_on_) {
                for (const size_t& band : not_off_total_) {
                    if (c_filter_status_[band] == kOn) {
                        sgc_values_[band] = zldsp::filter::getGainCompensation(filter_paras_[band]);
                    } else {
                        sgc_values_[band] = 0.0;
                    }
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
        c_output_stereo_ = output_stereo_.load(std::memory_order::relaxed);
        if (to_update_makeup_.check()) {
            c_makeup_gain_linear_ = makeup_gain_linear_.load(std::memory_order::relaxed);
            updateOutputGain();
        }
        if (to_update_delay_.check()) {
            const auto delay_second = delay_second_.load(std::memory_order::relaxed);
            const bool was_delay_on = c_delay_on_;
            c_delay_on_ = std::abs(delay_second) > 1e-6;
            delay_.setDelay(c_delay_on_ ? delay_second : 0.);
            if (c_delay_on_ && !was_delay_on) {
                delay_.reset();
            }
            const int new_delay_latency = delay_.getDelayInSamples();
            if (delay_latency_.exchange(new_delay_latency, std::memory_order::acq_rel) != new_delay_latency) {
                triggerAsyncUpdate();
            }
        }
    }

    template <bool bypass>
    void Controller::process(std::array<double*, 2> main_pointers, std::array<double*, 2> side_pointers,
                             const size_t num_samples) {
        prepareBuffer();
        if (c_delay_on_) {
            delay_.process(main_pointers, num_samples);
        }
        // copy pre buffer for FFT processing
        if (bypass || c_editor_on_ || c_match_bypass_on_) {
            zldsp::vector::copy(pre_main_pointers_[0], main_pointers[0], num_samples);
            zldsp::vector::copy(pre_main_pointers_[1], main_pointers[1], num_samples);
        }
        // copy solo buffer
        if (c_solo_on_) {
            if (c_solo_side_ || !c_dynamic_on_[c_solo_idx_]) {
                std::memset(solo_pointers_[0], 0, num_samples * sizeof(double));
                std::memset(solo_pointers_[1], 0, num_samples * sizeof(double));
            }
            switch (c_lrms_[c_solo_idx_]) {
            case FilterStereo::kStereo: {
                if (!c_solo_side_) {
                    zldsp::vector::copy(solo_pointers_[0], main_pointers[0], num_samples);
                    zldsp::vector::copy(solo_pointers_[1], main_pointers[1], num_samples);
                    solo_filter_.process(solo_pointers_, num_samples);
                }
                break;
            }
            case FilterStereo::kLeft: {
                std::memset(solo_pointers_[1], 0, num_samples * sizeof(double));
                if (!c_solo_side_) {
                    zldsp::vector::copy(solo_pointers_[0], main_pointers[0], num_samples);
                    solo_filter_.process({&solo_pointers_[0], 1}, num_samples);
                }
                break;
            }
            case FilterStereo::kRight: {
                std::memset(solo_pointers_[0], 0, num_samples * sizeof(double));
                if (!c_solo_side_) {
                    zldsp::vector::copy(solo_pointers_[1], main_pointers[1], num_samples);
                    solo_filter_.process({&solo_pointers_[1], 1}, num_samples);
                }
                break;
            }
            case FilterStereo::kMid: {
                if (!c_solo_side_) {
                    zldsp::vector::copy(solo_pointers_[0], main_pointers[0], num_samples);
                    zldsp::vector::copy(solo_pointers_[1], main_pointers[1], num_samples);
                    zldsp::splitter::InplaceMSSplitter<double>::split(
                        solo_pointers_[0], solo_pointers_[1], num_samples);
                    solo_filter_.process({&solo_pointers_[0], 1}, num_samples);
                }
                std::memset(solo_pointers_[1], 0, num_samples * sizeof(double));
                break;
            }
            case FilterStereo::kSide: {
                if (!c_solo_side_) {
                    zldsp::vector::copy(solo_pointers_[0], main_pointers[0], num_samples);
                    zldsp::vector::copy(solo_pointers_[1], main_pointers[1], num_samples);
                    zldsp::splitter::InplaceMSSplitter<double>::split(
                        solo_pointers_[0], solo_pointers_[1], num_samples);
                    solo_filter_.process({&solo_pointers_[1], 1}, num_samples);
                }
                std::memset(solo_pointers_[0], 0, num_samples * sizeof(double));
                break;
            }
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
        switch (c_filter_structure_) {
        case kMinimum:
        case kMatched:
        case kMixed:
        case kZero: {
            processDynamic(tdf_filters_, main_pointers, side_pointers, num_samples);
            break;
        }
        case kSVF: {
            processDynamic(svf_filters_, main_pointers, side_pointers, num_samples);
            break;
        }
        case kParallel: {
            processDynamic<std::array<zldsp::filter::DynamicParallel<double, kFilterSize>, kBandNum>, true, true>(
                parallel_filters_, main_pointers, side_pointers, num_samples);
            processDynamic<std::array<zldsp::filter::DynamicParallel<double, kFilterSize>, kBandNum>, true, false>(
                parallel_filters_, main_pointers, side_pointers, num_samples);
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
            zldsp::vector::copy(main_pointers[0], pre_main_pointers_[0], num_samples);
            zldsp::vector::copy(main_pointers[1], pre_main_pointers_[1], num_samples);
        }

        if (c_editor_on_) {
            analyzer_sender_.process({pre_main_pointers_, main_pointers, side_pointers}, num_samples);
            if (c_sgc_on_) {
                displayed_gain_.store(sgc_gain_.getCurrentGainLinear() * output_gain_.getCurrentGainLinear());
            } else {
                displayed_gain_.store(output_gain_.getCurrentGainLinear());
            }
        }

        if (c_solo_on_) {
            switch (c_lrms_[c_solo_idx_]) {
            case FilterStereo::kStereo:
            case FilterStereo::kLeft:
            case FilterStereo::kRight: {
                break;
            }
            case FilterStereo::kMid:
            case FilterStereo::kSide: {
                zldsp::splitter::InplaceMSSplitter<double>::combine(
                    solo_pointers_[0], solo_pointers_[1], num_samples);
                break;
            }
            }
            if constexpr (!bypass) {
                solo_gain_.process(solo_pointers_, num_samples);
                zldsp::vector::copy(main_pointers[0], solo_pointers_[0], num_samples);
                zldsp::vector::copy(main_pointers[1], solo_pointers_[1], num_samples);
            }
        }

        if (c_active_fir_ != nullptr) {
            processCorrections(c_active_fir_->fir, main_pointers, num_samples, bypass || (c_solo_on_ && !bypass));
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
        if (in_async_update_) {
            async_update_retriggered_ = true;
            return;
        }
        struct ScopeGuard {
            bool& flag;
            ~ScopeGuard() { flag = false; }
        } guard{in_async_update_};
        in_async_update_ = true;
        do {
            async_update_retriggered_ = false;
            preparePendingFIR();
            publishLatency();
        } while (async_update_retriggered_);
    }

    template <typename DynamicFilterArrayType, bool should_check_parallel, bool should_be_parallel>
    void Controller::processDynamic(DynamicFilterArrayType& dynamic_filters, std::array<double*, 2> main_pointers,
                                    std::array<double*, 2> side_pointers, const size_t num_samples) {
        std::array<double*, 2> dry_pointers = main_pointers;
        if constexpr (should_check_parallel && should_be_parallel) {
            dry_pointers = parallel_dry_pointers_;
            zldsp::vector::copy(dry_pointers[0], main_pointers[0], num_samples);
            zldsp::vector::copy(dry_pointers[1], main_pointers[1], num_samples);
        }
        processOneChannelDynamic<DynamicFilterArrayType, should_check_parallel, should_be_parallel>(
            dynamic_filters, 0, dry_pointers, main_pointers, side_pointers, side_pointers, num_samples);
        if (is_lr_on_) {
            processOneChannelDynamic<DynamicFilterArrayType, should_check_parallel, should_be_parallel>(
                dynamic_filters, 1, {&dry_pointers[0], 1}, {&main_pointers[0], 1},
                {&side_pointers[0], 1}, {&side_pointers[1], 1}, num_samples);
            processOneChannelDynamic<DynamicFilterArrayType, should_check_parallel, should_be_parallel>(
                dynamic_filters, 2, {&dry_pointers[1], 1}, {&main_pointers[1], 1},
                {&side_pointers[1], 1}, {&side_pointers[0], 1}, num_samples);
        }
        if (is_ms_on_) {
            if constexpr (should_check_parallel && should_be_parallel) {
                zldsp::splitter::InplaceMSSplitter<double>::split(dry_pointers[0], dry_pointers[1], num_samples);
            }
            zldsp::splitter::InplaceMSSplitter<double>::split(main_pointers[0], main_pointers[1], num_samples);
            zldsp::splitter::InplaceMSSplitter<double>::split(side_pointers[0], side_pointers[1], num_samples);

            processOneChannelDynamic<DynamicFilterArrayType, should_check_parallel, should_be_parallel>(
                dynamic_filters, 3, {&dry_pointers[0], 1}, {&main_pointers[0], 1},
                {&side_pointers[0], 1}, {&side_pointers[1], 1}, num_samples);
            processOneChannelDynamic<DynamicFilterArrayType, should_check_parallel, should_be_parallel>(
                dynamic_filters, 4, {&dry_pointers[1], 1}, {&main_pointers[1], 1},
                {&side_pointers[1], 1}, {&side_pointers[0], 1}, num_samples);

            zldsp::splitter::InplaceMSSplitter<double>::combine(main_pointers[0], main_pointers[1], num_samples);
            zldsp::splitter::InplaceMSSplitter<double>::combine(side_pointers[0], side_pointers[1], num_samples);
        }
    }

    template <typename DynamicFilterArrayType, bool should_check_parallel, bool should_be_parallel>
    void Controller::processOneChannelDynamic(DynamicFilterArrayType& dynamic_filters, const size_t lrms_idx,
                                              const std::span<double*> dry_pointers,
                                              const std::span<double*> main_pointers,
                                              const std::span<double*> side_pointers1,
                                              const std::span<double*> side_pointers2, const size_t num_samples) {
        constexpr bool kIsParallel = should_check_parallel && should_be_parallel;
        for (const size_t& i : not_off_indices_[lrms_idx]) {
            if constexpr (should_check_parallel) {
                const bool is_parallel = !zldsp::filter::isScaledPass(filter_paras_[i].filter_type)
                    && dynamic_filters[i].getShouldBeParallel();
                if (is_parallel != should_be_parallel) {
                    continue;
                }
            }
            if (c_filter_status_[i] == kBypass) {
                if (c_dynamic_on_[i]) {
                    const auto swap = dynamic_swap_[i].load(std::memory_order::relaxed);
                    if (dynamic_bypass_[i].load(std::memory_order::relaxed)) {
                        processOneBandDynamic<true, true, true, kIsParallel>(
                            dynamic_filters, i, dry_pointers, main_pointers,
                            swap ? side_pointers2 : side_pointers1, num_samples);
                    } else {
                        processOneBandDynamic<true, true, false, kIsParallel>(
                            dynamic_filters, i, dry_pointers, main_pointers,
                            swap ? side_pointers2 : side_pointers1, num_samples);
                    }
                } else {
                    processOneBandDynamic<true, false, false, kIsParallel>(
                        dynamic_filters, i, dry_pointers, main_pointers, side_pointers1, num_samples);
                }
            } else {
                if (c_dynamic_on_[i]) {
                    const auto swap = dynamic_swap_[i].load(std::memory_order::relaxed);
                    if (dynamic_bypass_[i].load(std::memory_order::relaxed)) {
                        processOneBandDynamic<false, true, true, kIsParallel>(
                            dynamic_filters, i, dry_pointers, main_pointers,
                            swap ? side_pointers2 : side_pointers1, num_samples);
                    } else {
                        processOneBandDynamic<false, true, false, kIsParallel>(
                            dynamic_filters, i, dry_pointers, main_pointers,
                            swap ? side_pointers2 : side_pointers1, num_samples);
                    }
                } else {
                    processOneBandDynamic<false, false, false, kIsParallel>(
                        dynamic_filters, i, dry_pointers, main_pointers, side_pointers1, num_samples);
                }
            }
        }
    }

    template <bool bypass, bool dynamic_on, bool dynamic_bypass, bool is_parallel, typename DynamicFilterArrayType>
    void Controller::processOneBandDynamic(DynamicFilterArrayType& dynamic_filters, const size_t i,
                                           [[maybe_unused]] const std::span<double*> dry_pointers,
                                           const std::span<double*> main_pointers,
                                           const std::span<double*> side_pointers,
                                           const size_t num_samples) {
        if constexpr (dynamic_on) {
            // copy side buffer
            side_copy_pointers_.clear();
            for (size_t chan = 0; chan < side_pointers.size(); ++chan) {
                zldsp::vector::copy(side_buffers[chan].data(), side_pointers[chan], num_samples);
                side_copy_pointers_.emplace_back(side_buffers[chan].data());
            }
            // calculate side total loudness if dynamic relative is on
            double side_total_loudness = 0.0;
            if (c_dynamic_th_relative_[i]) {
                for (size_t chan = 0; chan < side_pointers.size(); ++chan) {
                    const auto side_sum_sqr = zldsp::vector::sum_sqr(side_copy_pointers_[chan], num_samples);
                    side_total_loudness += side_sum_sqr / static_cast<double>(num_samples);
                }
                side_total_loudness = zldsp::chore::squareGainToDecibels(side_total_loudness);
            }
            // process side filter
            side_filters_[i].process(side_copy_pointers_, num_samples);
            // copy side buffer to solo buffer if needed
            if (c_solo_on_ && c_solo_side_ && c_solo_idx_ == i) {
                switch (c_lrms_[i]) {
                case FilterStereo::kStereo: {
                    zldsp::vector::copy(solo_pointers_[0], side_copy_pointers_[0], num_samples);
                    zldsp::vector::copy(solo_pointers_[1], side_copy_pointers_[1], num_samples);
                    break;
                }
                case FilterStereo::kLeft:
                case FilterStereo::kMid: {
                    zldsp::vector::copy(solo_pointers_[0], side_copy_pointers_[0], num_samples);
                    break;
                }
                case FilterStereo::kRight:
                case FilterStereo::kSide: {
                    zldsp::vector::copy(solo_pointers_[1], side_copy_pointers_[0], num_samples);
                    break;
                }
                }
            }
            // calculate side histogram loudness if dynamic learn is on
            if (c_dynamic_th_learn_[i]) {
                double side_current_loudness = 0.0;
                for (size_t chan = 0; chan < side_pointers.size(); ++chan) {
                    const auto side_sum_sqr = zldsp::vector::sum_sqr(side_copy_pointers_[chan], num_samples);
                    side_current_loudness += side_sum_sqr / static_cast<double>(num_samples);
                }
                side_current_loudness = zldsp::chore::squareGainToDecibels(side_current_loudness);
                constexpr double kMinLearnDB = -80.0;
                const auto learn_loudness = side_current_loudness - side_total_loudness;
                if (std::isfinite(side_current_loudness)
                    && std::isfinite(side_total_loudness)
                    && (!c_dynamic_th_relative_[i] || side_total_loudness > kMinLearnDB)
                    && learn_loudness > kMinLearnDB
                    && side_current_loudness > -120.0) {
                    // update histograms
                    slow_histograms_[i].setDecay(std::pow(slow_hist_unit_decay_, static_cast<double>(num_samples)));
                    slow_histograms_[i].push(learn_loudness);
                    slow_histograms_[i].getPercentiles(hist_percentiles_, hist_target_temp_, hist_results_);
                    learned_knees_[i].store(std::max(0.5 * (hist_results_[2] - hist_results_[0]), 2.0),
                                            std::memory_order::relaxed);
                    learned_thresholds_[i].store(hist_results_[1],
                                                 std::memory_order::release);

                    histograms_[i].setDecay(std::pow(hist_unit_decay_, static_cast<double>(num_samples)));
                    histograms_[i].push(learn_loudness);
                    histograms_[i].getPercentiles(hist_percentiles_, hist_target_temp_, hist_results_);
                    dynamic_side_handlers_[i].setKnee<false>(
                        std::max(0.5 * (hist_results_[2] - hist_results_[0]), 5.0));
                    if (c_dynamic_th_relative_[i]) {
                        dynamic_side_handlers_[i].setThreshold(
                            hist_results_[1] + side_total_loudness + c_dynamic_threshold_[i]);
                    } else {
                        dynamic_side_handlers_[i].setThreshold(
                            hist_results_[1] + c_dynamic_threshold_[i]);
                    }
                }
            } else {
                if (c_editor_on_) {
                    double side_current_loudness = 0.0;
                    for (size_t chan = 0; chan < side_pointers.size(); ++chan) {
                        const auto side_sum_sqr = zldsp::vector::sum_sqr(side_copy_pointers_[chan], num_samples);
                        side_current_loudness += side_sum_sqr / static_cast<double>(num_samples);
                    }
                    side_current_loudness = zldsp::chore::squareGainToDecibels(side_current_loudness);
                    dynamic_side_loudness_display_[i].store(side_current_loudness, std::memory_order::relaxed);
                }
                if (c_dynamic_th_relative_[i]) {
                    dynamic_side_handlers_[i].setThreshold(
                        side_total_loudness + c_dynamic_threshold_[i]);
                }
            }
        }
        // process the actual filter
        if constexpr (is_parallel) {
            dynamic_filters[i].template processParallel<bypass, dynamic_on, dynamic_bypass>(
                dry_pointers, main_pointers, parallel_scratch_pointers_, side_copy_pointers_, num_samples);
        } else {
            if constexpr (!dynamic_on) {
                if (zldsp::filter::isScaledPass(filter_paras_[i].filter_type)) {
                    scaled_pass_filters_[i].template process<bypass>(main_pointers, num_samples);
                    return;
                }
            }
            dynamic_filters[i].template processDynamic<bypass, dynamic_on, dynamic_bypass>(
                main_pointers, side_copy_pointers_, num_samples);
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
            table[correction_mask_](processor, main_pointers, num_samples, bypass);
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
            paras.filter_type = c_solo_side_ ? zldsp::filter::kHighPass : zldsp::filter::kLowPass;
            break;
        }
        case zldsp::filter::kHighShelf:
        case zldsp::filter::kScaledLowPass:
        case zldsp::filter::kLowPass: {
            paras.q = std::sqrt(2.0) * 0.5;
            paras.filter_type = c_solo_side_ ? zldsp::filter::kLowPass : zldsp::filter::kHighPass;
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
