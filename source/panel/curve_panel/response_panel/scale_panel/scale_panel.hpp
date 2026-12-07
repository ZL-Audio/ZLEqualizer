// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "../../../../state/ui_state.hpp"

#include "../../../../gui/attachment/combobox_attachment.hpp"
#include "../../../../gui/attachment/component_updater.hpp"
#include "../../../../gui/combobox/compact_combobox/compact_combobox.hpp"
#include "scale_label_panel.hpp"

namespace zlpanel {
    class ScalePanel final : public juce::Component {
    public:
        explicit ScalePanel(PluginProcessor& p, zlgui::UIState& base,
                            const multilingual::TooltipHelper& tooltip_helper);

        int getIdealWidth() const;

        float getGradientWidth() const;

        void resized() override;

        void repaintCallBackSlow();

    private:
        static constexpr float kFFTAlpha = .5f;

        zlgui::UIState& base_;
        zlgui::attachment::ComponentUpdater updater_;

        ScaleLabelPanel scale_label_panel_;

        zlgui::combobox::CompactCombobox eq_max_box_;
        zlgui::attachment::ComboBoxAttachment<true> eq_max_attach_;

        zlgui::combobox::CompactCombobox fft_top_box_;
        zlgui::attachment::ComboBoxAttachment<true> fft_top_attach_;

        zlgui::combobox::CompactCombobox fft_min_box_;
        zlgui::attachment::ComboBoxAttachment<true> fft_min_attach_;

        int c_fft_top_idx_{-1};
        bool use_wide_layout_{false};

        float getUnitHeight() const;

        void updateFFTMinChoices(int fft_top_idx);

        void updateWideLayout(int fft_top_idx, int fft_min_idx);
    };
}
