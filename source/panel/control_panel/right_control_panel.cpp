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
        auto_button_(base.gui,
                     juce::Drawable::createFromImageData(BinaryData::circle_a_svg, BinaryData::circle_a_svgSize),
                     true, tooltip_helper.getToolTipText(multilingual::kBandDynamicAuto)),
        relative_button_(base.gui,
                         juce::Drawable::createFromImageData(BinaryData::circle_r_svg, BinaryData::circle_r_svgSize),
                         true, tooltip_helper.getToolTipText(multilingual::kBandDynamicRelative)),
        extra_button_(base.gui,
                      juce::Drawable::createFromImageData(BinaryData::up_arrow_svg, BinaryData::up_arrow_svgSize),
                      true, tooltip_helper.getToolTipText(multilingual::kBandDynamicExtra)),
        side_lr_box_(combobox_helper::makeStereoIcons(), base.gui,
                     tooltip_helper.getToolTipText(multilingual::kBandSideStereoMode)),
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
        th_slider_("Threshold", base.gui,
                   tooltip_helper.getToolTipText(multilingual::kBandDynamicThreshold)),
        knee_slider_("Knee", base.gui,
                     tooltip_helper.getToolTipText(multilingual::kBandDynamicKnee)),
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

        auto_button_.setImageAlpha(.5f, .75f, 1.f, 1.f);
        addAndMakeVisible(auto_button_);
        auto_button_.getButton().onClick = [this]() {
            if (base_.getSelectedBand() < zlp::kBandNum) {
                turnOnOffAuto();
            }
        };

        relative_button_.setImageAlpha(.5f, .75f, 1.f, 1.f);
        addAndMakeVisible(relative_button_);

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

        link_button_.setImageAlpha(.5f, .75f, 1.f, 1.f);
        addAndMakeVisible(link_button_);

        const auto popup_option =
            juce::PopupMenu::Options().withPreferredPopupDirection(juce::PopupMenu::Options::PopupDirection::upwards);
        const auto box_alignment = combobox_helper::getAlignment(base_.gui.getComboboxAlignment());
        ftype_box_.getLAF().setItemAlignment(box_alignment);
        slope_box_.getLAF().setAlignment(zlgui::combobox::Alignment::kRight);
        for (auto& box : {&ftype_box_, &slope_box_}) {
            box->getLAF().setOption(popup_option);
            addAndMakeVisible(box);
        }
        ftype_box_.getBox().onChange = [this]() {
            if (ftype_box_.getBox().getSelectedItemIndex() == 0 && slope_box_.getBox().getSelectedId() == 1) {
                slope_box_.getBox().setSelectedId(2, juce::sendNotificationSync);
            }
        };

        for (auto& s : {&th_slider_, &knee_slider_}) {
            if (base_.gui.getValueStyle() == zlgui::ValueStyle::kNormal) {
                s->setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {2, 2, 1, 0, 1, 0}});
            } else {
                s->setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {1, 1, 0, 0, 1, 0}});
            }
            addAndMakeVisible(s);
        }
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
        const auto font_size = base_.gui.getFontSize();
        const auto slider_width = getSliderWidth(font_size);
        const auto small_slider_width = getSmallSliderWidth(font_size);
        const auto padding = getPaddingSize(font_size);

        return 5 * padding + 2 * (padding / 2) + 2 * slider_width + 2 * small_slider_width;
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

        auto top_bound = bound.removeFromTop(button_height);
        const auto w_padding = (2 * slider_width + padding - 5 * button_height) / 4;
        bypass_button_.setBounds(top_bound.removeFromLeft(button_height));
        top_bound.removeFromLeft(w_padding);
        auto_button_.setBounds(top_bound.removeFromLeft(button_height));
        top_bound.removeFromLeft(w_padding);
        relative_button_.setBounds(top_bound.removeFromLeft(button_height));
        top_bound.removeFromLeft(w_padding);
        extra_button_.setBounds(top_bound.removeFromLeft(button_height));
        top_bound.removeFromLeft(w_padding);
        const auto box_inset = bypass_button_.getButton().getEdgeIndent() / 2;
        side_lr_box_.setBounds(top_bound.removeFromLeft(button_height).reduced(box_inset));
        top_bound.removeFromLeft(2 * slider_width + 2 * padding - 5 * button_height - 4 * w_padding);
        link_button_.setBounds(top_bound.removeFromLeft(button_height));
        top_bound.removeFromLeft(padding);
        slope_box_.setBounds(top_bound.removeFromRight(slider_width));
        top_bound.removeFromRight(padding);
        ftype_box_.setBounds(top_bound);

        const auto h_padding = (bound.getHeight() - 2 * slider_height) / 4;
        {
            auto temp_bound = bound.removeFromLeft(slider_width);
            temp_bound.removeFromBottom(h_padding);
            knee_slider_.setBounds(temp_bound.removeFromBottom(slider_height));
            temp_bound.removeFromBottom(2 * h_padding);
            th_slider_.setBounds(temp_bound.removeFromBottom(slider_height));
        }
        bound.removeFromLeft(padding);
        {
            auto temp_bound = bound.removeFromLeft(slider_width);
            temp_bound.removeFromBottom(h_padding);
            release_slider_.setBounds(temp_bound.removeFromBottom(slider_height));
            temp_bound.removeFromBottom(2 * h_padding);
            attack_slider_.setBounds(temp_bound.removeFromBottom(slider_height));
        }
        bound.removeFromLeft(padding);
        {
            auto temp_bound = bound.removeFromLeft(small_slider_width);
            freq_label_.setBounds(temp_bound.removeFromTop(label_height));
            freq_slider_.setBounds(temp_bound);
        }
        bound.removeFromLeft(padding);
        {
            auto temp_bound = bound.removeFromLeft(small_slider_width);
            q_label_.setBounds(temp_bound.removeFromTop(label_height));
            q_slider_.setBounds(temp_bound);
        }

        const auto dragging_distance = getSliderDraggingDistance(font_size);
        th_slider_.setMouseDragSensitivity(dragging_distance);
        knee_slider_.setMouseDragSensitivity(dragging_distance);
        attack_slider_.setMouseDragSensitivity(dragging_distance);
        release_slider_.setMouseDragSensitivity(dragging_distance);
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
            auto_attachment_ = std::make_unique<zlgui::attachment::ButtonAttachment<true>>(
                auto_button_.getButton(), p_ref_.parameters_, zlp::PDynamicLearn::kID + band_s, updater_,
                juce::dontSendNotification);
            relative_attachment_ = std::make_unique<zlgui::attachment::ButtonAttachment<true>>(
                relative_button_.getButton(), p_ref_.parameters_, zlp::PDynamicRelative::kID + band_s, updater_);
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
            th_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                th_slider_.getSlider(), p_ref_.parameters_, zlp::PThreshold::kID + band_s, updater_);
            th_slider_.setComponentID(zlp::PThreshold::kID + band_s);
            th_slider_.visibilityChanged();
            knee_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                knee_slider_.getSlider(), p_ref_.parameters_, zlp::PKneeW::kID + band_s, updater_);
            knee_slider_.setComponentID(zlp::PKneeW::kID + band_s);
            knee_slider_.visibilityChanged();
            attack_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                attack_slider_.getSlider(), p_ref_.parameters_, zlp::PAttack::kID + band_s, updater_);
            attack_slider_.setComponentID(zlp::PAttack::kID + band_s);
            attack_slider_.visibilityChanged();
            release_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                release_slider_.getSlider(), p_ref_.parameters_, zlp::PRelease::kID + band_s, updater_);
            release_slider_.setComponentID(zlp::PRelease::kID + band_s);
            release_slider_.visibilityChanged();
            updateFreqMax(freq_max_);
            q_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                q_slider_.getSlider1(), p_ref_.parameters_, zlp::PSideQ::kID + band_s, updater_);
            q_slider_.setComponentID(zlp::PSideQ::kID + band_s);
            q_slider_.visibilityChanged();
        } else {
            bypass_attachment_.reset();
            auto_attachment_.reset();
            relative_attachment_.reset();
            side_lr_attachment_.reset();
            side_lr_box_.setComponentID({});
            link_attachment_.reset();
            ftype_ptr_ = nullptr;
            slope_ptr_ = nullptr;
            ftype_attachment_.reset();
            slope_attachment_.reset();
            th_attachment_.reset();
            knee_attachment_.reset();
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

    void RightControlPanel::turnOnOffAuto() {
        const auto band = base_.getSelectedBand();
        if (!auto_button_.getButton().getToggleState()) {
            const auto learned_th = p_ref_.getController().getLearnedThreshold(band);
            if (std::isfinite(learned_th)) {
                auto* th_para = p_ref_.parameters_.getParameter(zlp::PThreshold::kID + std::to_string(band));
                updateValue(th_para,
                            th_para->convertTo0to1(static_cast<float>(learned_th)));
                auto* knee_para = p_ref_.parameters_.getParameter(zlp::PKneeW::kID + std::to_string(band));
                updateValue(knee_para,
                            knee_para->convertTo0to1(static_cast<float>(p_ref_.getController().getLearnedKnee(band))));
            }
        } else {
            auto* th_para = p_ref_.parameters_.getParameter(zlp::PThreshold::kID + std::to_string(band));
            updateValue(th_para, th_para->getDefaultValue());
        }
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
