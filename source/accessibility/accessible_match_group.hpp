// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <functional>

#include "accessible_slider.hpp"
#include "accessible_widgets.hpp"

namespace zlpanel {
    class MatchControlPanel;
}

namespace zlaccessibility {
    /**
     * provide keyboard access to EQ matching while the visual panel owns the analysis and presets
     */
    class AccessibleMatchGroup final : public AccessibleGroup {
    public:
        /**
         * track which control should announce the result of an asynchronous target update
         */
        enum class SyncReason { kRefresh, kOpen, kTarget, kPreset };

        /**
         * bind the accessible controls to the editor's existing match panel
         * @param panel the panel that owns the active target, settings and fit results
         * @param overlay_host the shared text editor host
         * @param on_close close the panel and return to the band controls
         */
        AccessibleMatchGroup(zlpanel::MatchControlPanel& panel, AccessibleOverlayHost& overlay_host,
                             std::function<void()> on_close);

        /**
         * mirror mouse edits and report changes in analysis and fitting progress
         * @param reason repeat the status on open and let the target and preset controls report their own changes
         * @param toggle_focused also announce status while focus remains on the EQ Match checkbox
         */
        void syncFromState(SyncReason reason = SyncReason::kRefresh, bool toggle_focused = false);

    private:
        zlpanel::MatchControlPanel& panel_;
        AccessibleComboBox target_box_;
        juce::TextButton load_button_;
        AccessibleSlider shift_slider_{"Shift", zlpanel::value_format::kMatchShift, UnitKind::kSignedDecibels};
        AccessibleSlider scale_slider_{"Scale", zlpanel::value_format::kMatchScale, UnitKind::kNormalizedPercent};
        AccessibleSlider tilt_slider_{"Tilt", zlpanel::value_format::kMatchTilt, UnitKind::kDecibelsPerOctave};
        AccessibleComboBox limit_box_;
        juce::TextButton fit_button_;
        AccessibleSlider num_band_slider_{"Number of Bands", zlpanel::value_format::kMatchNumBands};
        juce::TextButton save_button_;
        juce::TextButton reset_button_;
        juce::TextButton close_button_;

        int last_target_id_{0};
        int last_limit_index_{-1};
        SyncReason pending_status_reason_{SyncReason::kRefresh};

        /**
         * @param button the control that opened the preset chooser
         * @return a callback that restores focus and announces the result after the chooser closes
         */
        std::function<void(const juce::String&)> makePresetCallback(juce::TextButton& button);

        /**
         * @return the current analysis instructions or fitting result
         */
        [[nodiscard]] juce::String getStatus() const;

        /**
         * expose the fitted band count and move focus to the fit button if the result disappears
         */
        void syncBandCount();

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AccessibleMatchGroup)
    };
}
