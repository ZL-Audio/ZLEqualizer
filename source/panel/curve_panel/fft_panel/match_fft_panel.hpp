// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "../../../state/ui_state.hpp"

#include "../../../PluginProcessor.hpp"
#include "../../helper/helper.hpp"
#include "../../../dsp/analyzer/fft_analyzer/fft_analyzer_receiver.hpp"
#include "../../../dsp/analyzer/fft_analyzer/spectrum_smoother.hpp"
#include "../../../dsp/analyzer/fft_analyzer/spectrum_tilter.hpp"
#include "../../../dsp/analyzer/fft_analyzer/spectrum_accumulator.hpp"
#include "../../../dsp/interpolation/interpolation.hpp"
#include "../../../chore/eq_match/eq_match_optimizer.hpp"
#include "../../../chore/thread/notifier.hpp"
#include "match_legend_panel.hpp"

namespace zlpanel {
    class MeterDisplayPanel;

    class MatchFFTPanel final : public juce::Component,
                                private juce::AsyncUpdater,
                                private juce::Timer {
    public:
        static constexpr size_t kNumPoints = 128;

        enum class SideMode {
            kSide, kPreset, kFlat, kBalance, kNatural,
        };

        enum class MatchPhase {
            kAnalyze, kMatch
        };

        explicit MatchFFTPanel(PluginProcessor& p, zlgui::UIState& base);

        ~MatchFFTPanel() override;

        void paint(juce::Graphics& g) override;

        void run(const juce::Thread& thread, MeterDisplayPanel* meter_panel);

        void resized() override;

        void loadFromPreset(const std::vector<float>& freqs, const std::vector<float>& dbs);

        void saveToPreset(std::vector<float>& freqs, std::vector<float>& dbs);

        /**
         * request a new target curve, including when switching between presets
         * @param mode the selected target
         */
        void setSideMode(SideMode mode);

        void setDiffDrawOn(bool is_on);

        void setDiffScale(float diff_scale);

        void setDiffShift(float diff_shift);

        void setDiffSlope(float diff_slope);

        void setMatchPhase(MatchPhase match_phase);

        MatchPhase getMatchPhase() const;

        /**
         * @return true until the analyzer has processed the latest target selection
         */
        [[nodiscard]] bool isTargetUpdating() const;

        /**
         * @return true when the current target has a difference curve with enough signal
         */
        [[nodiscard]] bool isDiffReady() const;

        void setMatchLimit(float match_limit);

        void updateMatchNumBand(size_t num_band);

        void resetAnalyzer();

    private:
        PluginProcessor& p_ref_;
        zlgui::UIState& base_;
        MatchLegendPanel legend_panel_;

        std::atomic<SideMode> side_mode_{SideMode::kBalance};
        std::atomic<uint64_t> target_revision_{0};

        std::atomic<float>& fft_top_db_idx_ref_;
        float c_fft_top_db_{0.f};

        std::atomic<float>& fft_min_db_idx_ref_;
        float c_fft_range_db_{0.f};

        std::atomic<float>& eq_max_db_idx_ref_;
        float c_eq_max_db_{0.f};

        std::atomic<float> &fft_smooth_oct_value_idx_ref_;
        std::atomic<float> &fft_smooth_erb_value_idx_ref_;
        std::atomic<float> &fft_smooth_type_idx_ref_;
        int fft_smooth_oct_value_idx_{-1};
        int fft_smooth_erb_value_idx_{-1};
        int fft_smooth_type_idx_{-1};

        zldsp::vector::aligned_vector<float> raw_freqs_{}, raw_dbs_{};
        zldsp::vector::aligned_vector<float> freqs_{};
        std::array<zldsp::vector::aligned_vector<float>, 2> dbs_{};
        zldsp::vector::aligned_vector<float> xs_{};
        zldsp::vector::aligned_vector<float> ys_{};
        std::array<TriBuffer<juce::Path>, 3> paths_;

        double c_sample_rate_{0.0};
        int fft_size_{0};

        std::atomic<float> width_{0.f}, height_{0.f};
        std::atomic<float> font_size_{0.1f};
        float y_k_{0.f}, y_b_{0.f};
        float c_k_{0.f}, c_b_{0.f};
        zlchore::thread::Notifier to_update_xs_para_{true};
        zlchore::thread::Notifier to_update_ys_para_{true};
        zlchore::thread::Notifier to_update_curve_para_{true};
        bool update_target_curve_{true};

        zldsp::analyzer::FFTAnalyzerProcessor processor_;
        std::array<zldsp::analyzer::FFTAnalyzerReceiver, 2> receivers_{
            zldsp::analyzer::FFTAnalyzerReceiver{processor_},
            zldsp::analyzer::FFTAnalyzerReceiver{processor_}
        };
        std::array<zldsp::analyzer::SpectrumAccumulator, 2> accumulators_;
        zldsp::analyzer::SpectrumSmoother smoother_;
        zldsp::analyzer::SpectrumTilter tilter_;
        std::unique_ptr<zldsp::interpolation::SeqMakima<float>> interpolator_;

        std::mutex save_freq_mutex_;
        std::mutex save_db_mutex_;

        std::mutex load_preset_mutex_;
        std::vector<float> preset_freqs_;
        std::vector<float> preset_dbs_;

        bool c_diff_draw_off_{false};
        std::atomic<bool> diff_draw_off_{false};
        std::array<std::atomic<float>, kNumPoints> drawing_dbs_{};
        alignas(64) std::array<float, kNumPoints> c_drawing_dbs_{};
        zlchore::thread::Notifier to_update_drawing_{};
        float drawing_k_{1.f}, drawing_b_{0.f}, drawing_p_scale_{0.f};
        size_t drawing_pre_idx_{0};
        float drawing_pre_db_{0.f};

        std::atomic<float> diff_scale_{1.f}, diff_shift_{0.f};
        alignas(64) std::array<float, kNumPoints> c_diff_tilt_{};
        std::atomic<float> diff_slope_{0.f};
        zlchore::thread::Notifier to_update_diff_slope_{};

        uint64_t next_fit_id_{0};
        std::atomic<uint64_t> current_fit_id_{0};
        std::atomic<uint64_t> active_fit_id_{0};
        std::atomic<uint64_t> published_fit_id_{0};
        TriBuffer<zlchore::eq_match::FitResult> match_result_;

        std::atomic<float> match_limit_{12.f};

        static constexpr double kMinDiffSignalSeconds = 4.0;
        static constexpr float kMinSignalPower = 1e-8f;

        uint64_t main_signal_samples_{0};
        std::atomic<bool> diff_ready_{false};
        std::atomic<uint64_t> diff_revision_{0};

        std::atomic<uint32_t> pending_resets_{0};
        bool pending_fifo_discard_{false};

        void runAnalyze(const juce::Thread& thread, MeterDisplayPanel* meter_panel);

        void runMatch(const juce::Thread& thread, uint64_t fit_id);

        void processMainFFT(size_t num_samples);

        void processSideFFT(size_t num_samples);

        void processTargetPreset();

        void processTargetFlat();

        void processTargetBalance();

        void processTargetNatural();

        void processDiff(SideMode mode);

        void createPath(juce::Path& path) const;

        void mouseDown(const juce::MouseEvent& event) override;

        void mouseDrag(const juce::MouseEvent& event) override;

        void mouseDoubleClick(const juce::MouseEvent& event) override;

        void updateMatchFilters(std::span<const zldsp::filter::FilterParameters> bands);

        void handleAsyncUpdate() override;

        void timerCallback() override;
    };
}
