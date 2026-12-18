// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "right_control_panel.hpp"
#include <cmath>
#include "../helper/combobox_helper.hpp"
#include "BinaryData.h"

namespace zlpanel {
    RightControlPanel::RightControlPanel(PluginProcessor& p,
                                         zlgui::UIState& base,
                                         const multilingual::TooltipHelper& tooltip_helper) :
        p_ref_(p), base_(base), updater_(),
        control_background_(base),
        bypass_button_(base.gui,
                       juce::Drawable::createFromImageData(BinaryData::bypass_svg, BinaryData::bypass_svgSize),
                       true, tooltip_helper.getToolTipText(multilingual::kBandDynamicBypass)),
        reference_box_(zlp::PThresholdReference::kChoices, base.gui,
                       tooltip_helper.getToolTipText(multilingual::kBandDynamicReference)),
        mode_box_(zlp::PThresholdMode::kChoices, base.gui,
                  tooltip_helper.getToolTipText(multilingual::kBandDynamicMode)),
        extra_button_(base.gui,
                      juce::Drawable::createFromImageData(BinaryData::up_arrow_svg, BinaryData::up_arrow_svgSize),
                      true, tooltip_helper.getToolTipText(multilingual::kBandDynamicExtra)),
        side_lr_box_(combobox_helper::makeStereoIcons(), base.gui,
                     tooltip_helper.getToolTipText(multilingual::kBandSideStereoMode)),
        mono_icon_(*base.mono_icon, juce::BoundsToEnclose::contentBounds),
        link_button_(base.gui,
                     juce::Drawable::createFromImageData(BinaryData::link_svg, BinaryData::link_svgSize),
                     true, tooltip_helper.getToolTipText(multilingual::kBandDynamicSideLink)),
        ftype_box_(zlp::PSideFilterType::kChoices, base.gui,
                   tooltip_helper.getToolTipText(multilingual::kBandDynamicSideFilterType)),
        slope_box_(juce::StringArray{
                       "6 dB/oct", "12 dB/oct", "24 dB/oct", "36 dB/oct",
                       "48 dB/oct", "72 dB/oct", "96 dB/oct"
                   }, base.gui,
                   tooltip_helper.getToolTipText(multilingual::kBandDynamicSideFilterSlope)),
        absolute_th_slider_("Threshold", base.gui,
                            tooltip_helper.getToolTipText(multilingual::kBandDynamicThreshold)),
        relative_th_slider_("Threshold", base.gui,
                            tooltip_helper.getToolTipText(multilingual::kBandDynamicThreshold)),
        offset_slider_("Offset", base.gui,
                       tooltip_helper.getToolTipText(multilingual::kBandDynamicOffset)),
        knee_slider_("Knee", base.gui,
                     tooltip_helper.getToolTipText(multilingual::kBandDynamicKnee)),
        knee_scale_slider_("Knee %", base.gui,
                           tooltip_helper.getToolTipText(multilingual::kBandDynamicKneeScale)),
        attack_slider_("Attack", base.gui,
                       tooltip_helper.getToolTipText(multilingual::kBandDynamicAttack)),
        release_slider_("Release", base.gui,
                        tooltip_helper.getToolTipText(multilingual::kBandDynamicRelease)),
        label_laf_(base.gui),
        freq_label_("", "FREQ"),
        q_label_("", "Q"),
        freq_slider_("", base.gui,
                     tooltip_helper.getToolTipText(multilingual::kBandDynamicSideFreq)),
        q_slider_("", base.gui,
                  tooltip_helper.getToolTipText(multilingual::kBandDynamicSideQ)) {
        control_background_.setBufferedToImage(true);
        addAndMakeVisible(control_background_);

        bypass_button_.setImageAlpha(1.f, 1.f, .5f, .75f);
        addAndMakeVisible(bypass_button_);

        extra_button_.setImageAlpha(.5f, .75f, 1.f, 1.f);
        addAndMakeVisible(extra_button_);
        extra_button_.getButton().onClick = [this]() {
            const auto extra_visible =
                static_cast<double>(base_.getPanelProperty(zlgui::PanelSettingIdx::kDynamicExtraPanel)) > 0.5;
            if (extra_visible != extra_button_.getToggleState()) {
                base_.setPanelProperty(zlgui::PanelSettingIdx::kDynamicExtraPanel, extra_visible ? 0.0 : 1.0);
            }
        };

        combobox_helper::setupBandStereoBox(side_lr_box_);
        addAndMakeVisible(side_lr_box_);
        addChildComponent(mono_icon_);

        link_button_.setImageAlpha(.5f, .75f, 1.f, 1.f);
        addAndMakeVisible(link_button_);

        const auto popup_option =
            juce::PopupMenu::Options().withPreferredPopupDirection(juce::PopupMenu::Options::PopupDirection::upwards);
        const auto box_alignment = combobox_helper::getAlignment(base_.gui.getComboboxAlignment());
        for (auto* box : {&reference_box_, &mode_box_}) {
            box->getBox().onChange = [this]() { updateThresholdControls(); };
        }
        for (auto* box : {&reference_box_, &mode_box_, &ftype_box_, &slope_box_}) {
            box->getLAF().setItemAlignment(box_alignment);
            box->getLAF().setOption(popup_option);
            addAndMakeVisible(box);
        }
        slope_box_.getLAF().setAlignment(zlgui::combobox::Alignment::kRight);
        ftype_box_.getBox().onChange = [this]() {
            if (ftype_box_.getBox().getSelectedItemIndex() == 0 && slope_box_.getBox().getSelectedId() == 1) {
                slope_box_.getBox().setSelectedId(2, juce::sendNotificationSync);
            }
        };

        for (auto* s : {&absolute_th_slider_, &relative_th_slider_, &offset_slider_, &knee_slider_}) {
            if (base_.gui.getValueStyle() == zlgui::ValueStyle::kNormal) {
                s->setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {2, 2, 1, 0, 1, 0}});
            } else {
                s->setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {1, 1, 0, 0, 1, 0}});
            }
            addAndMakeVisible(s);
        }
        knee_scale_slider_.value_formatter_ = [](const double value) { return zlgui::ValueToText{}(value) + "%"; };
        knee_scale_slider_.permitted_characters_ = "-0123456789.%";
        addAndMakeVisible(knee_scale_slider_);
        updateThresholdControls();

        for (auto& s : {&attack_slider_, &release_slider_}) {
            if (base_.gui.getValueStyle() == zlgui::ValueStyle::kNormal) {
                s->setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {2, 2, 1, 0, 1, 0}});
            } else {
                s->setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {2, 1, 0, 0, 1, 0}});
            }
            addAndMakeVisible(s);
        }

        label_laf_.setFontScale(1.5f);
        for (auto& l : {&freq_label_, &q_label_}) {
            l->setLookAndFeel(&label_laf_);
            l->setJustificationType(juce::Justification::centred);
            l->setInterceptsMouseClicks(false, false);
            addAndMakeVisible(l);
        }

        freq_slider_.setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k1K, {2, 1, 0, 1, 0, 0}});
        freq_slider_.permitted_characters_ = "-0123456789.kK#ABCDEFG";
        freq_slider_.string_formatter_ = freq_note::getFrequencyFromNote;
        addAndMakeVisible(freq_slider_);

        q_slider_.setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k1K, {2, 1, 0, 1, 0, 0}});
        addAndMakeVisible(q_slider_);

        ftype_box_.addMouseListener(this, false);
        freq_slider_.addMouseListener(this, false);
        q_slider_.addMouseListener(this, false);

        setInterceptsMouseClicks(false, true);

        base_.getPanelValueTree().addListener(this);
    }

    RightControlPanel::~RightControlPanel() {
        base_.getPanelValueTree().removeListener(this);
    }

    int RightControlPanel::getIdealWidth() const {
        return getDynamicPanelWidth(base_.gui.getFontSize());
    }

    void RightControlPanel::resized() {
        const auto font_size = base_.gui.getFontSize();
        const auto slider_width = getSliderWidth(font_size);
        const auto slider_height = getSliderHeight(font_size);
        const auto button_height = getButtonSize(font_size);
        const auto small_slider_width = getSmallSliderWidth(font_size);
        const auto label_height = juce::roundToInt(base_.gui.getFontSize() * 1.5f) + 1;
        const auto padding = getPaddingSize(font_size);

        auto bound = getLocalBounds();
        changeBackgroundBound();

        bound.reduce(padding + padding / 2, padding);

        // reserve enough width for "Manual" in both modes
        const auto mode_width = juce::roundToInt(4.9f * font_size);
        const auto reference_width = slider_width / 2;
        auto top = bound.removeFromTop(button_height);
        auto side = top.removeFromRight(3 * small_slider_width + padding - mode_width);
        top.removeFromRight(padding);
        const auto gap = (top.getWidth() - 3 * button_height - reference_width - mode_width) / 4;
        bypass_button_.setBounds(top.removeFromLeft(button_height));
        top.removeFromLeft(gap);
        reference_box_.setBounds(top.removeFromLeft(reference_width));
        top.removeFromLeft(gap);
        mode_box_.setBounds(top.removeFromLeft(mode_width));
        top.removeFromLeft(gap);
        extra_button_.setBounds(top.removeFromLeft(button_height));
        link_button_.setBounds(top.removeFromRight(button_height));

        const auto box_inset = bypass_button_.getButton().getEdgeIndent() / 2;
        side_lr_box_.setBounds(side.removeFromLeft(button_height).reduced(box_inset));
        mono_icon_.setTransformToFit(side_lr_box_.getBounds().toFloat(), juce::RectanglePlacement::centred);
        side.removeFromLeft(padding);
        slope_box_.setBounds(side.removeFromRight(slider_width));
        side.removeFromRight(padding);
        ftype_box_.setBounds(side);

        const auto q_bound = bound.removeFromRight(small_slider_width);
        bound.removeFromRight(padding);
        const auto freq_bound = bound.removeFromRight(small_slider_width);
        bound.removeFromRight(padding);
        freq_label_.setBounds(freq_bound.withHeight(label_height));
        freq_slider_.setBounds(freq_bound.withTrimmedTop(label_height));
        q_label_.setBounds(q_bound.withHeight(label_height));
        q_slider_.setBounds(q_bound.withTrimmedTop(label_height));

        const auto column_width = (bound.getWidth() - padding) / 2;
        const auto h_padding = (bound.getHeight() - 2 * slider_height) / 4;
        bound.removeFromBottom(h_padding);
        auto bottom_row = bound.removeFromBottom(slider_height);
        bound.removeFromBottom(2 * h_padding);
        auto top_row = bound.removeFromBottom(slider_height);
        const auto threshold_bound = top_row.removeFromLeft(column_width);
        for (auto* slider : {&absolute_th_slider_, &relative_th_slider_, &offset_slider_}) {
            slider->setBounds(threshold_bound);
        }
        top_row.removeFromLeft(padding);
        knee_slider_.setBounds(top_row);
        knee_scale_slider_.setBounds(top_row);
        attack_slider_.setBounds(bottom_row.removeFromLeft(column_width));
        bottom_row.removeFromLeft(padding);
        release_slider_.setBounds(bottom_row);

        const auto dragging_distance = getSliderDraggingDistance(font_size);
        for (auto* s : {&absolute_th_slider_, &relative_th_slider_, &offset_slider_,
                        &knee_slider_, &knee_scale_slider_, &attack_slider_, &release_slider_}) {
            s->setMouseDragSensitivity(dragging_distance);
        }
        freq_slider_.setMouseDragSensitivity(dragging_distance);
        q_slider_.setMouseDragSensitivity(dragging_distance);
    }

    void RightControlPanel::repaintCallBackSlow() {
        updater_.updateComponents();
        if (ftype_ptr_ == nullptr || slope_ptr_ == nullptr) {
            return;
        }
        const auto ftype = static_cast<int>(std::round(ftype_ptr_->load(std::memory_order::relaxed)));
        const auto is_band_pass = ftype == 0;
        band_helper::updateSlopeBox(slope_box_.getBox(), *slope_ptr_, is_band_pass);
        if (c_side_ftype_ != ftype) {
            c_side_ftype_ = ftype;
            const auto is_all = c_side_ftype_ == zlp::PSideFilterType::kAllI;
            slope_box_.setEditable(!is_all);
            q_slider_.setEditable(is_band_pass);
            q_label_.setAlpha(is_band_pass ? 1.f : .5f);
        }
    }

    void RightControlPanel::updateBand() {
        if (base_.getSelectedBand() < zlp::kBandNum) {
            const auto band_s = std::to_string(base_.getSelectedBand());
            bypass_attachment_ = std::make_unique<zlgui::attachment::ButtonAttachment<true>>(
                bypass_button_.getButton(), p_ref_.parameters_, zlp::PDynamicBypass::kID + band_s, updater_);
            reference_attachment_ = std::make_unique<zlgui::attachment::ComboBoxAttachment<true>>(
                reference_box_.getBox(), p_ref_.parameters_, zlp::PThresholdReference::kID + band_s, updater_);
            reference_box_.setComponentID(zlp::PThresholdReference::kID + band_s);
            mode_attachment_ = std::make_unique<zlgui::attachment::ComboBoxAttachment<true>>(
                mode_box_.getBox(), p_ref_.parameters_, zlp::PThresholdMode::kID + band_s, updater_);
            mode_box_.setComponentID(zlp::PThresholdMode::kID + band_s);
            side_lr_attachment_ = std::make_unique<zlgui::attachment::ComboBoxAttachment<true>>(
                side_lr_box_.getBox(), p_ref_.parameters_, zlp::PSideLRMode::kID + band_s, updater_);
            side_lr_box_.setComponentID(zlp::PSideLRMode::kID + band_s);
            link_attachment_ = std::make_unique<zlgui::attachment::ButtonAttachment<true>>(
                link_button_.getButton(), p_ref_.parameters_, zlp::PSideLink::kID + band_s, updater_);
            ftype_ptr_ = p_ref_.parameters_.getRawParameterValue(zlp::PSideFilterType::kID + band_s);
            slope_ptr_ = p_ref_.parameters_.getRawParameterValue(zlp::PSideOrder::kID + band_s);
            ftype_attachment_ = std::make_unique<zlgui::attachment::ComboBoxAttachment<true>>(
                ftype_box_.getBox(), p_ref_.parameters_, zlp::PSideFilterType::kID + band_s, updater_,
                juce::dontSendNotification);
            slope_attachment_ = std::make_unique<zlgui::attachment::ComboBoxAttachment<true>>(
                slope_box_.getBox(), p_ref_.parameters_, zlp::PSideOrder::kID + band_s, updater_,
                juce::dontSendNotification);
            const auto attach_slider = [&](auto& slider, auto& attachment, const std::string& id) {
                attachment = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                    slider.getSlider(), p_ref_.parameters_, id + band_s, updater_);
                slider.setComponentID(id + band_s);
                slider.visibilityChanged();
            };
            attach_slider(absolute_th_slider_, absolute_th_attachment_, zlp::PAbsoluteThreshold::kID);
            attach_slider(relative_th_slider_, relative_th_attachment_, zlp::PRelativeThreshold::kID);
            attach_slider(offset_slider_, offset_attachment_, zlp::PAutoThresholdOffset::kID);
            attach_slider(knee_slider_, knee_attachment_, zlp::PKneeW::kID);
            attach_slider(knee_scale_slider_, knee_scale_attachment_, zlp::PAutoKneeScale::kID);
            attach_slider(attack_slider_, attack_attachment_, zlp::PAttack::kID);
            attach_slider(release_slider_, release_attachment_, zlp::PRelease::kID);
            updateFreqMax(freq_max_);
            q_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                q_slider_.getSlider1(), p_ref_.parameters_, zlp::PSideQ::kID + band_s, updater_);
            q_slider_.setComponentID(zlp::PSideQ::kID + band_s);
            q_slider_.visibilityChanged();
        } else {
            bypass_attachment_.reset();
            reference_attachment_.reset();
            reference_box_.setComponentID({});
            mode_attachment_.reset();
            mode_box_.setComponentID({});
            side_lr_attachment_.reset();
            side_lr_box_.setComponentID({});
            link_attachment_.reset();
            ftype_ptr_ = nullptr;
            slope_ptr_ = nullptr;
            ftype_attachment_.reset();
            slope_attachment_.reset();
            absolute_th_attachment_.reset();
            relative_th_attachment_.reset();
            offset_attachment_.reset();
            knee_attachment_.reset();
            knee_scale_attachment_.reset();
            attack_attachment_.reset();
            release_attachment_.reset();
            freq_attachment_.reset();
            q_attachment_.reset();
        }
    }

    void RightControlPanel::updateFreqMax(const double freq_max) {
        freq_max_ = freq_max;
        if (base_.getSelectedBand() < zlp::kBandNum) {
            freq_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                freq_slider_.getSlider1(), p_ref_.parameters_,
                zlp::PSideFreq::kID + std::to_string(base_.getSelectedBand()),
                zlp::getLogMidRange(10.0, freq_max, 1000.0, 0.1), updater_);
            freq_slider_.setComponentID(zlp::PSideFreq::kID + std::to_string(base_.getSelectedBand()));
            freq_slider_.visibilityChanged();
        } else {
            freq_attachment_.reset();
        }
    }

    void RightControlPanel::updateThresholdControls() {
        const auto automatic = mode_box_.getBox().getSelectedItemIndex() == 1;
        const auto relative = reference_box_.getBox().getSelectedItemIndex() == 1;
        absolute_th_slider_.setVisible(!automatic && !relative);
        relative_th_slider_.setVisible(!automatic && relative);
        offset_slider_.setVisible(automatic);
        knee_slider_.setVisible(!automatic);
        knee_scale_slider_.setVisible(automatic);
    }

    void RightControlPanel::mouseDown(const juce::MouseEvent&) {
        if (const auto band = base_.getSelectedBand(); band < zlp::kBandNum) {
            updateValue(p_ref_.parameters_.getParameter(zlp::PSideLink::kID + std::to_string(band)), 0.f);
        }
    }

    void RightControlPanel::mouseDrag(const juce::MouseEvent& event) {
        if (const auto band = base_.getSelectedBand(); band < zlp::kBandNum) {
            if (event.originalComponent == &freq_slider_ || event.originalComponent == &q_slider_) {
                updateValue(p_ref_.parameters_.getParameter(zlp::PSideLink::kID + std::to_string(band)), 0.f);
            }
        }
    }

    void RightControlPanel::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails&) {
        if (const auto band = base_.getSelectedBand(); band < zlp::kBandNum) {
            if (event.originalComponent == &freq_slider_ || event.originalComponent == &q_slider_) {
                updateValue(p_ref_.parameters_.getParameter(zlp::PSideLink::kID + std::to_string(band)), 0.f);
            }
        }
    }

    void RightControlPanel::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property) {
        if (base_.isPanelIdentifier(zlgui::PanelSettingIdx::kDynamicExtraPanel, property)) {
            const auto extra_visible =
                static_cast<double>(base_.getPanelProperty(zlgui::PanelSettingIdx::kDynamicExtraPanel)) > 0.5;
            if (extra_visible != extra_button_.getToggleState()) {
                extra_button_.getButton().setToggleState(extra_visible, juce::sendNotificationSync);
            }
            changeBackgroundBound();
        }
    }

    void RightControlPanel::changeBackgroundBound() {
        const auto extra_visible =
            static_cast<double>(base_.getPanelProperty(zlgui::PanelSettingIdx::kDynamicExtraPanel)) > 0.5;
        const auto bound = getLocalBounds();
        if (extra_visible) {
            control_background_.setBounds({bound.getX(), bound.getY() - bound.getHeight(),
                                           bound.getWidth(), bound.getHeight() + bound.getHeight()});
        } else {
            control_background_.setBounds(bound);
        }
    }
}
