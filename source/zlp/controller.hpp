// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <limits>
#include <mutex>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "zlp_definitions.hpp"

#include "../dsp/filter/empty_filter/empty.hpp"
#include "../dsp/filter/dynamic_filter/dynamic_tdf.hpp"
#include "../dsp/filter/dynamic_filter/dynamic_svf.hpp"
#include "../dsp/filter/dynamic_filter/dynamic_parallel.hpp"
#include "../dsp/filter/scaled_pass/scaled_pass.hpp"
#include "../dsp/filter/gain_compensation/gain_compensation.hpp"

#include "../dsp/filter/fir_filter/match_correction/match_calculator.hpp"
#include "../dsp/filter/fir_filter/mixed_correction/mixed_calculator.hpp"
#include "../dsp/filter/fir_filter/zero_correction/zero_calculator.hpp"

#include "stereo_fir_processor.hpp"
#include "band_transition.hpp"

#include "../dsp/analyzer/analyzer_base/analyzer_sender_base.hpp"
#include "../dsp/splitter/inplace_ms_splitter.hpp"
#include "../dsp/histogram/histogram.hpp"

#include "../dsp/loudness/lufs_matcher.hpp"
#include "../dsp/gain/gain.hpp"

#include "../dsp/delay/integer_delay.hpp"

#include "../chore/thread/notifier.hpp"

namespace zlp {
    template <typename T, std::size_t N, typename... Args, std::size_t... I>
    constexpr std::array<T, N> make_array_of_impl(std::index_sequence<I...>, Args&&... args) {
        return {{(static_cast<void>(I), T(std::forward<Args>(args)...))...}};
    }

    template <typename T, std::size_t N, typename... Args>
    constexpr std::array<T, N> make_array_of(Args&&... args) {
        return make_array_of_impl<T, N>(std::make_index_sequence<N>{}, std::forward<Args>(args)...);
    }

    class Controller final : private juce::AsyncUpdater {
        static_assert(ZL_ENABLE_FILTER_SCALED_PASS != 0, "zlp::Controller requires ZL_ENABLE_FILTER_SCALED_PASS to be enabled.");

    public:
        static constexpr size_t kFilterSize = 16;

        explicit Controller(juce::AudioProcessor& processor);

        ~Controller() override;

        void prepare(double sample_rate, size_t max_num_samples);

        [[nodiscard]] bool isPrepared() const noexcept {
            return prepared_.load(std::memory_order::seq_cst);
        }

        void preparePendingFIRForStoppedRestore();

        // call once per host block on the audio thread
        void setMonoInputs(bool main_mono, bool side_mono);

        template <bool bypass = false>
        void process(std::array<double*, 2> main_pointers,
                     std::array<double*, 2> side_pointers,
                     size_t num_samples);

        void setFilterStructure(const FilterStructure filter_structure) {
            // order the request and the ready check against the engine reset in prepare()
            filter_structure_.store(filter_structure, std::memory_order::seq_cst);
            if (isFIRStructure(filter_structure) && isPrepared()) {
                const auto slot = firModeIndex(filter_structure);
                if (ready_fir_engines_[slot].load(std::memory_order::seq_cst) == nullptr) {
                    triggerAsyncUpdate();
                }
            }
            to_update_.signal();
        }

        void setFilterStatus(const size_t idx, const FilterStatus filter_status) {
            const auto previous = filter_status_[idx].exchange(filter_status, std::memory_order::relaxed);
            if (previous == kOff && filter_status != kOff) {
                to_reset_band_[idx].signal();
            }
            to_update_status_.signal();
            to_update_.signal();
        }

        void setFilterType(const size_t idx, const zldsp::filter::FilterType type) {
            auto& filter = emptys_[idx];
            const auto previous = filter.getFilterType();
            filter.setFilterType(type);
            if (zldsp::filter::isGainFilter(previous) != zldsp::filter::isGainFilter(type)) {
                dynamic_parameters_[idx].reset_auto_threshold.signal();
            }
            empty_update_flags_[idx].signal();
            to_update_.signal();
        }

        void setPassScaleON(const size_t idx, const bool pass_scale_on) {
            pass_scale_on_[idx].store(pass_scale_on, std::memory_order::relaxed);
            empty_update_flags_[idx].signal();
            to_update_.signal();
        }

        /**
         * set the magnitude scale of a band's scaled low/high-pass filter
         * @param idx the band index
         * @param scale a finite magnitude scale in [0, 1]
         */
        void setScale(const size_t idx, const double scale) {
            scales_[idx].store(scale, std::memory_order::relaxed);
            empty_update_flags_[idx].signal();
            to_update_.signal();
        }

        void setLRMS(const size_t idx, const FilterStereo filter_stereo) {
            lrms_[idx].store(filter_stereo, std::memory_order::relaxed);
            to_update_lrms_.signal();
            to_update_.signal();
        }

        void setDynamicON(const size_t idx, const bool dynamic_on) {
            auto& params = dynamic_parameters_[idx];
            const auto previous = params.on.exchange(dynamic_on, std::memory_order::relaxed);
            if (dynamic_on != previous) {
                params.reset_auto_threshold.signal();
            }
            to_update_dynamic_.signal();
            to_update_.signal();
        }

        void setDynamicBypass(const size_t idx, const bool dynamic_bypass) {
            dynamic_parameters_[idx].bypass.store(dynamic_bypass, std::memory_order::relaxed);
            to_update_.signal();
        }

        void setDynamicRelative(const size_t idx, const bool is_relative) {
            auto& params = dynamic_parameters_[idx];
            if (params.relative.exchange(is_relative, std::memory_order::relaxed) != is_relative) {
                params.reset_auto_threshold.signal();
            }
            params.threshold_update.signal();
            to_update_.signal();
        }

        void setSideLRMS(const size_t idx, const FilterStereo stereo) {
            dynamic_parameters_[idx].side_lrms.store(stereo, std::memory_order::relaxed);
            to_update_.signal();
        }

        void setDynamicAuto(const size_t idx, const bool automatic) {
            auto& params = dynamic_parameters_[idx];
            const auto previous = params.automatic.exchange(automatic, std::memory_order::relaxed);
            if (automatic != previous) {
                params.reset_auto_threshold.signal();
            }
            params.threshold_update.signal();
            to_update_.signal();
        }

        void setDynamicAbsoluteThreshold(const size_t idx, const double threshold) {
            auto& params = dynamic_parameters_[idx];
            params.absolute_threshold.store(threshold, std::memory_order::relaxed);
            params.threshold_update.signal();
            to_update_.signal();
        }

        void setDynamicRelativeThreshold(const size_t idx, const double threshold) {
            auto& params = dynamic_parameters_[idx];
            params.relative_threshold.store(threshold, std::memory_order::relaxed);
            params.threshold_update.signal();
            to_update_.signal();
        }

        void setDynamicThresholdOffset(const size_t idx, const double offset) {
            auto& params = dynamic_parameters_[idx];
            params.offset.store(offset, std::memory_order::relaxed);
            params.threshold_update.signal();
            to_update_.signal();
        }

        void setDynamicKnee(const size_t idx, const double knee) {
            auto& params = dynamic_parameters_[idx];
            params.knee.store(knee, std::memory_order::relaxed);
            params.threshold_update.signal();
            to_update_.signal();
        }

        void setDynamicKneeScale(const size_t idx, const double scale) {
            auto& params = dynamic_parameters_[idx];
            params.knee_scale.store(scale, std::memory_order::relaxed);
            params.threshold_update.signal();
            to_update_.signal();
        }

        void setDynamicAttack(const size_t idx, const double attack) {
            auto& params = dynamic_parameters_[idx];
            params.attack.store(attack, std::memory_order::relaxed);
            params.ar_update.signal();
            to_update_.signal();
        }

        void setDynamicRelease(const size_t idx, const double release) {
            auto& params = dynamic_parameters_[idx];
            params.release.store(release, std::memory_order::relaxed);
            params.ar_update.signal();
            to_update_.signal();
        }

        void setDynamicSmooth(const size_t idx, const double smooth) {
            auto& params = dynamic_parameters_[idx];
            params.smooth.store(smooth, std::memory_order::relaxed);
            params.smooth_update.signal();
            params.extra_update.signal();
            to_update_.signal();
        }

        void setDynamicRMSLength(const size_t idx, const double rms_length) {
            auto& params = dynamic_parameters_[idx];
            params.rms_length.store(rms_length, std::memory_order::relaxed);
            params.rms_length_update.signal();
            params.extra_update.signal();
            to_update_.signal();
        }

        void setDynamicRMSMix(const size_t idx, const double rms_mix) {
            auto& params = dynamic_parameters_[idx];
            params.rms_mix.store(rms_mix, std::memory_order::relaxed);
            params.rms_mix_update.signal();
            params.extra_update.signal();
            to_update_.signal();
        }

        std::array<zldsp::filter::Empty, kBandNum>& getEmptyFilters() {
            return emptys_;
        }

        std::array<zldsp::filter::Empty, kBandNum>& getSideEmptyFilters() {
            return side_emptys_;
        }

        void setEditorON(bool editor_on);

        void setMatchBypassON(const bool is_on) {
            match_bypass_on_.store(is_on, std::memory_order::relaxed);
            to_update_ui_.signal();
            to_update_.signal();
        }

        auto& getAnalyzerSender() {
            return analyzer_sender_;
        }

        std::array<zlchore::thread::Notifier, kBandNum>& getEmptyUpdateFlags() {
            return empty_update_flags_;
        }

        std::array<zlchore::thread::Notifier, kBandNum>& getSideEmptyUpdateFlags() {
            return side_empty_update_flags_;
        }

        auto& getUpdateFlag() {
            return to_update_;
        }

        double getCurrentGain(const size_t idx) const {
            return current_gains_[idx].load(std::memory_order::relaxed);
        }

        double getSideLoudness(const size_t idx) const {
            return dynamic_side_loudness_display_[idx].load(std::memory_order::relaxed);
        }

        void setSoloWholeIdx(const size_t idx) {
            solo_whole_idx_.store(idx, std::memory_order::relaxed);
            to_update_solo_.signal();
            to_update_.signal();
        }

        void setSoloGain(const double gain) {
            solo_gain_db_.store(gain, std::memory_order::relaxed);
            to_update_solo_gain_.signal();
            to_update_.signal();
        }

        double getSoloGain() const {
            return solo_gain_db_.load(std::memory_order::relaxed);
        }

        void resetSoloGain() {
            solo_gain_db_.store(0., std::memory_order::relaxed);
            to_reset_solo_gain_.signal();
            to_update_solo_gain_.signal();
            to_update_.signal();
        }

        void setMakeupGain(const double gain) {
            makeup_gain_linear_.store(zldsp::chore::decibelsToGain(gain), std::memory_order::relaxed);
            to_update_makeup_.signal();
            to_update_output_.signal();
            to_update_.signal();
        }

        void setSGCON(const bool f) {
            sgc_on_.store(f, std::memory_order::relaxed);
            to_update_output_.signal();
            to_update_.signal();
        }

        void setLoudnessMatchON(const bool f) {
            if (f == getLoudnessMatchON()) {
                return;
            }
            loudness_match_state_.store(f ? LoudnessMatchState::kStarting : LoudnessMatchState::kOff,
                                        std::memory_order::relaxed);
            to_update_output_.signal();
            to_update_.signal();
        }

        bool getLoudnessMatchON() const {
            return loudness_match_state_.load(std::memory_order::relaxed) != LoudnessMatchState::kOff;
        }

        double getLUFSMatcherDiff() const {
            if (loudness_match_state_.load(std::memory_order_acquire) != LoudnessMatchState::kOn) {
                return std::numeric_limits<double>::quiet_NaN();
            }
            return loudness_matcher_.getDiff();
        }

        void setAGCON(const bool f) {
            agc_on_.store(f, std::memory_order::relaxed);
            to_update_output_.signal();
            to_update_.signal();
        }

        void setPhaseFlipON(const bool f) {
            phase_flip_on_.store(f, std::memory_order::relaxed);
            to_update_output_.signal();
            to_update_.signal();
        }

        void setOutputStereo(const FilterStereo stereo) {
            output_stereo_.store(stereo, std::memory_order::relaxed);
            to_update_output_.signal();
            to_update_.signal();
        }

        void setDelay(const double delay_second) {
            delay_second_.store(delay_second, std::memory_order::relaxed);
            to_update_delay_.signal();
            to_update_output_.signal();
            to_update_.signal();
        }

        double getDisplayedGain() const {
            return displayed_gain_.load(std::memory_order::relaxed);
        }

    private:
        juce::AudioProcessor& p_ref_;
        zlchore::thread::Notifier to_update_{false};
        // filter structure
        std::atomic<FilterStructure> filter_structure_{};
        FilterStructure c_filter_structure_{zlp::FilterStructure::kMinimum};
        // filter status
        std::array<std::atomic<FilterStatus>, kBandNum> filter_status_{};
        std::array<zlchore::thread::Notifier, kBandNum> to_reset_band_{};
        std::array<FilterStatus, kBandNum> c_filter_status_{};
        std::vector<size_t> not_off_total_{};
        zlchore::thread::Notifier to_update_status_{false};
        // filter l/r/m/s
        bool c_main_mono_{false}, c_side_mono_{false};
        std::array<std::atomic<FilterStereo>, kBandNum> lrms_{};
        std::array<FilterStereo, kBandNum> c_lrms_{};
        zlchore::thread::Notifier to_update_lrms_{false};
        bool is_lr_on_{false}, is_ms_on_{false};
        // not off indices for stereo/l/r/m/s
        using ChannelIndices = std::array<std::vector<size_t>, 5>;
        ChannelIndices not_off_indices_{};
        // empty filters for holding atomic parameters
        std::array<zldsp::filter::Empty, kBandNum> emptys_{};
        std::array<zlchore::thread::Notifier, kBandNum> empty_update_flags_{};
        std::array<zldsp::filter::Empty, kBandNum> side_emptys_{};
        std::array<zlchore::thread::Notifier, kBandNum> side_empty_update_flags_{};
        std::array<zldsp::filter::FilterParameters, kBandNum> filter_paras_{};
        std::array<zldsp::filter::FilterParameters, kBandNum> side_filter_paras_{};
        std::array<std::atomic<bool>, kBandNum> pass_scale_on_{};
        std::array<std::atomic<double>, kBandNum> scales_ = make_array_of<std::atomic<double>, kBandNum>(1.0);
        std::array<double, kBandNum> c_scales_{};
        // dynamic handlers
        std::array<zldsp::filter::DynamicSideHandler<double>, kBandNum> dynamic_side_handlers_
            = make_array_of<zldsp::filter::DynamicSideHandler<double>, kBandNum>();
        // dynamic TDF filters
        std::array<zldsp::filter::DynamicTDF<double, kFilterSize>, kBandNum> tdf_filters_
            = [&]<size_t... Is>(std::index_sequence<Is...>) {
                return std::array{
                    zldsp::filter::DynamicTDF<double, kFilterSize>{std::get<Is>(dynamic_side_handlers_)}...
                };
            }(std::make_index_sequence<std::tuple_size_v<decltype(dynamic_side_handlers_)>>());
        // dynamic SVF filters
        std::array<zldsp::filter::DynamicSVF<double, kFilterSize>, kBandNum> svf_filters_
            = [&]<size_t... Is>(std::index_sequence<Is...>) {
                return std::array{
                    zldsp::filter::DynamicSVF<double, kFilterSize>{std::get<Is>(dynamic_side_handlers_)}...
                };
            }(std::make_index_sequence<std::tuple_size_v<decltype(dynamic_side_handlers_)>>());
        // dynamic parallel filters
        std::array<zldsp::filter::DynamicParallel<double, kFilterSize>, kBandNum> parallel_filters_
            = [&]<size_t... Is>(std::index_sequence<Is...>) {
                return std::array{
                    zldsp::filter::DynamicParallel<double, kFilterSize>{std::get<Is>(dynamic_side_handlers_)}...
                };
            }(std::make_index_sequence<std::tuple_size_v<decltype(dynamic_side_handlers_)>>());
        // standalone scaled low/high-pass filters shared across all filter structures
        std::array<zldsp::filter::ScaledPass<double>, kBandNum> scaled_pass_filters_{};
        // fades after switching a band or changing its type/order
        std::array<BandTransition<kFilterSize>, kBandNum> transitions_{};
        // apply the first state after prepare() immediately
        bool allow_transitions_{false};
        // shared audio buffers
        struct StereoBuffer {
            std::array<double*, 2> channels{};

            StereoBuffer() = default;

            StereoBuffer(const StereoBuffer&) = delete;

            StereoBuffer& operator=(const StereoBuffer&) = delete;

            void prepare(const size_t max_num_samples) {
                for (size_t chan = 0; chan < channels.size(); ++chan) {
                    buffers_[chan].resize(max_num_samples);
                    channels[chan] = buffers_[chan].data();
                }
            }

        private:
            std::array<std::vector<double>, 2> buffers_{};
        };

        StereoBuffer parallel_dry_{}, parallel_scratch_{};
        StereoBuffer transition_input_{}, transition_previous_{};
        StereoBuffer side_ms_buffer_{}, side_buffer_{}, pre_main_buffer_{}, solo_buffer_{};
        using SideInputs = std::array<std::span<double*>, 5>;
        // side-chain filters
        std::array<zldsp::filter::TDF<double, kFilterSize / 2>, kBandNum> side_filters_{};
        // bands whose FIR correction needs updating
        std::array<bool, kBandNum> res_update_flags_{};
        // correction indices for stereo/l/r/m/s
        struct CorrectionIndices {
            std::vector<size_t> all{};
            ChannelIndices by_channel{};
            size_t mask{};

            CorrectionIndices();

            void rebuild(const ChannelIndices& not_off, const std::array<FilterStatus, kBandNum>& status,
                         const std::array<bool, kBandNum>& dynamic_on);
        };

        bool to_update_correction_indices_{false};
        CorrectionIndices correction_indices_{};
        static constexpr size_t kNumFIRModes = 3;

        static constexpr bool isFIRStructure(const FilterStructure structure) noexcept {
            return structure == kMatched || structure == kMixed || structure == kZero;
        }

        static constexpr size_t firModeIndex(const FilterStructure structure) noexcept {
            switch (structure) {
            case kMatched:
                return 0;
            case kMixed:
                return 1;
            case kZero:
                return 2;
            case kMinimum:
            case kSVF:
            case kParallel:
            default:
                return kNumFIRModes;
            }
        }

        struct FIRDesigners {
            zldsp::filter::Ideal<float, kFilterSize> ideal{};
            zldsp::filter::TDF<float, kFilterSize> tdf{};
            zldsp::filter::scaled_pass::Designer<zldsp::filter::IvantsovCoeff> scaled_tdf{};

            void prepare(const double sample_rate) {
                ideal.prepare(sample_rate);
                tdf.prepare(sample_rate, 0, 0);
            }
        };

        struct FIREngine {
            std::unique_ptr<zldsp::fft::RFFT<float>> fft{};
            std::unique_ptr<zldsp::filter::CorrectionCalculator<kBandNum, kFilterSize>> calculator{};
            StereoFIRProcessor<double> fir;

            FIREngine(std::unique_ptr<zldsp::filter::CorrectionCalculator<kBandNum, kFilterSize>> calc,
                      const size_t default_fft_order, const size_t start_idx)
                : calculator(std::move(calc)),
                  fir(fft, default_fft_order, start_idx) {
            }

            void prepare(const double sample_rate) {
                fir.prepare(sample_rate);
                calculator->prepare(fir.getNumBin());
            }
        };

        static std::unique_ptr<FIREngine> createFIREngine(size_t slot, double sample_rate);

        FIREngine* prepareRequestedFIRLocked();

        void prepareAnalyzerLocked();

        void prepareLatencyLocked();

        bool updateLatency(const FIREngine* engine, int delay_samples);

        void publishLatency();

        // lazy FIR and analyzer preparation
        double sample_rate_{48000.0};
        std::atomic<bool> prepared_{false};
        std::mutex prepare_mutex_{};
        double prepared_sample_rate_{0.0};
        size_t prepared_max_num_samples_{0};
        enum class LatencyPublishState { kIdle, kPublishing, kPending };
        std::atomic<LatencyPublishState> latency_publish_state_{LatencyPublishState::kIdle};
        // total FIR and lookahead latency in samples
        std::atomic<int> latency_samples_{0};
        std::unique_ptr<FIRDesigners> owned_res_designers_{};
        std::array<std::unique_ptr<FIREngine>, kNumFIRModes> owned_fir_engines_{};
        // lock-free publication pointers read by the audio thread
        std::atomic<FIRDesigners*> ready_res_designers_{nullptr};
        std::array<std::atomic<FIREngine*>, kNumFIRModes> ready_fir_engines_{};
        // audio-thread cached active pointers for current c_filter_structure_
        FIRDesigners* c_res_designers_{nullptr};
        FIREngine* c_active_fir_{nullptr};

        // dynamic parameters shared with the audio thread
        struct DynamicParameters {
            std::atomic<bool> on{}, bypass{};
            std::atomic<FilterStereo> side_lrms{FilterStereo::kStereo};
            std::atomic<bool> relative{}, automatic{};
            std::atomic<double> absolute_threshold{}, relative_threshold{}, offset{}, knee{}, knee_scale{1.0};
            zlchore::thread::Notifier threshold_update{}, reset_auto_threshold{};
            std::atomic<double> attack{}, release{};
            zlchore::thread::Notifier ar_update{};
            std::atomic<double> smooth{}, rms_length{}, rms_mix{};
            zlchore::thread::Notifier smooth_update{}, rms_length_update{}, rms_mix_update{};
            zlchore::thread::Notifier extra_update{};
        };

        std::array<DynamicParameters, kBandNum> dynamic_parameters_{};
        zlchore::thread::Notifier to_update_dynamic_{false};
        // audio-thread cached dynamic settings
        std::array<bool, kBandNum> c_dynamic_on_{};
        std::array<FilterStereo, kBandNum> c_side_lrms_{};
        bool side_layout_changed_{false};
        bool is_side_ms_on_{false};
        std::array<bool, kBandNum> c_dynamic_th_relative_{};
        std::array<bool, kBandNum> c_dynamic_th_auto_{};
        std::array<double, kBandNum> c_relative_threshold_{}, c_threshold_offset_{}, c_knee_scale_{};
        // broadband reference for manual and auto relative thresholds
        std::array<double, kBandNum> relative_powers_{};
        // dynamic auto-threshold
        static constexpr double kMinAutoKnee = 5.0;
        static constexpr double kInvalidThreshold = std::numeric_limits<double>::quiet_NaN();
        struct AutoThresholdState {
            struct Window {
                size_t num_samples{};
                double side_sum_sqr{}, total_sum_sqr{};

                double getLevel(bool relative) const;
            };

            Window window{};
            double threshold{kInvalidThreshold};
            double knee{kMinAutoKnee};
            zldsp::histogram::Histogram<double> histogram{-80.0, 0.0, 80};

            void reset();
        };

        size_t auto_window_samples_{1};
        std::array<AutoThresholdState, kBandNum> auto_threshold_states_{};
        // array to hold dynamic gains
        std::array<std::atomic<double>, kBandNum> current_gains_{};
        std::array<std::atomic<double>, kBandNum> dynamic_side_loudness_display_{};

        std::atomic<bool> editor_on_{false};
        bool c_editor_on_{false};
        std::atomic<bool> match_bypass_on_{false};
        bool c_match_bypass_on_{false};
        zlchore::thread::Notifier to_update_ui_{false};

        static constexpr size_t kAnalyzerStreamNum = 3;
        zldsp::analyzer::AnalyzerSenderBase<double, kAnalyzerStreamNum> analyzer_sender_{};
        std::atomic<bool> analyzer_initialized_{false};
        // solo related
        struct SoloState {
            bool on{false}, side{false};
            size_t idx{};

            void select(const size_t whole_idx) {
                on = whole_idx != 2 * kBandNum;
                if (on) {
                    side = whole_idx >= kBandNum;
                    idx = side ? whole_idx - kBandNum : whole_idx;
                }
            }

            bool matches(const size_t band) const {
                return on && idx == band;
            }
        };

        zldsp::filter::TDF<double, kFilterSize / 2> solo_filter_;
        zlchore::thread::Notifier to_update_solo_{false};
        std::atomic<size_t> solo_whole_idx_{2 * kBandNum};
        SoloState c_solo_{};
        zlchore::thread::Notifier to_reset_solo_gain_{false};
        zlchore::thread::Notifier to_update_solo_gain_{false};
        std::atomic<double> solo_gain_db_{0.};
        zldsp::gain::Gain<double> solo_gain_{};
        // static gain compensation
        zlchore::thread::Notifier to_update_output_{false};
        std::atomic<bool> sgc_on_{false};
        bool c_sgc_on_{false};
        std::array<double, kBandNum> sgc_values_{};
        double c_sgc_gain_linear_{1.};
        zldsp::gain::Gain<double> sgc_gain_{};
        // auto gain compensation
        std::atomic<bool> agc_on_{false};
        bool c_agc_on_{false};
        double pre_square_sum_{1.};
        double c_agc_gain_linear_{1.};
        // loudness matcher
        enum class LoudnessMatchState { kOff, kStarting, kOn };
        std::atomic<LoudnessMatchState> loudness_match_state_{LoudnessMatchState::kOff};
        bool c_loudness_matcher_on_{false};
        zldsp::loudness::LUFSMatcher<double> loudness_matcher_{true};
        // makeup gain
        zlchore::thread::Notifier to_update_makeup_{false};
        std::atomic<double> makeup_gain_linear_{};
        double c_makeup_gain_linear_{};
        zldsp::gain::Gain<double> output_gain_{};
        std::atomic<double> displayed_gain_{1.};
        // phase flip
        std::atomic<bool> phase_flip_on_{false};
        bool c_phase_flip_on_{false};
        // final output stereo selection
        std::atomic<FilterStereo> output_stereo_{FilterStereo::kStereo};
        FilterStereo c_output_stereo_{FilterStereo::kStereo};
        // lookahead
        std::atomic<double> delay_second_{0.};
        zlchore::thread::Notifier to_update_delay_{false};
        bool c_delay_on_{false};
        zldsp::delay::IntegerDelay<double> delay_{};

        double getRequestedDelaySeconds() const;

        void prepareBuffer();

        void prepareUIStatus();

        void prepareStatus();

        void prepareDynamics();

        void prepareOneBandDynamics(size_t i);

        void prepareLRMS();

        FilterStatus switchFilterStatus(size_t i, FilterStatus status, bool structure_changed);

        void startTransition(size_t i);

        [[nodiscard]] zldsp::filter::FilterParameters getFilterParameters(size_t i) const;

        void updateFilterParameters(size_t i);

        void updateSideFilterParameters(size_t i);

        void prepareFilters(bool structure_changed, bool update_lrms);

        void prepareCorrection();

        void prepareOutput();

        void prepareDynamicParameters();

        double updateRelativeLevel(size_t i, double block_power, size_t num_samples);

        void resetDetector(size_t i);

        void processAutoThreshold(size_t i, std::span<double*> side_pointers, size_t num_samples);

        void handleAsyncUpdate() override;

        template <typename DynamicFilterArrayType, bool should_check_parallel = false, bool should_be_parallel = false>
        void processDynamic(DynamicFilterArrayType& dynamic_filters,
                            std::array<double*, 2> main_pointers,
                            const SideInputs& side_inputs,
                            size_t num_samples);

        template <typename DynamicFilterArrayType, bool should_check_parallel, bool should_be_parallel>
        void processOneChannelDynamic(DynamicFilterArrayType& dynamic_filters,
                                      size_t lrms_idx,
                                      std::span<double*> dry_pointers,
                                      std::span<double*> main_pointers,
                                      const SideInputs& side_inputs,
                                      size_t num_samples);

        template <bool bypass = false, bool dynamic_on = false, bool dynamic_bypass = false,
                  bool is_parallel = false, typename DynamicFilterArrayType>
        void processOneBandDynamic(DynamicFilterArrayType& dynamic_filters,
                                   size_t i,
                                   std::span<double*> dry_pointers,
                                   std::span<double*> main_pointers,
                                   std::span<double*> side_pointers,
                                   size_t num_samples);

        template <bool is_parallel, typename ProcessBand>
        void processTransition(size_t i, std::span<double*> dry_pointers, std::span<double*> main_pointers,
                               size_t num_samples, ProcessBand&& process_band);

        void processCorrections(StereoFIRProcessor<double>& processor, std::span<double*> main_pointers,
                                size_t num_samples, bool bypass);

        template <bool force>
        void updateSoloFilter(zldsp::filter::FilterParameters paras);

        void updateSGC();

        void updateOutputGain();
    };

    extern template void Controller::process<true>(std::array<double*, 2>, std::array<double*, 2>, size_t);

    extern template void Controller::process<false>(std::array<double*, 2>, std::array<double*, 2>, size_t);
}
