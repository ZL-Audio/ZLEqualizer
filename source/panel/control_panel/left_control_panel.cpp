// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "left_control_panel.hpp"
#include "../helper/combobox_helper.hpp"
#include "BinaryData.h"

namespace zlpanel {
    LeftControlPanel::LeftControlPanel(PluginProcessor& p,
                                       zlgui::UIState& base,
                                       const multilingual::TooltipHelper& tooltip_helper) :
        p_ref_(p), base_(base), updater_(),
        control_background_(base),
        close_button_(base.gui,
                      juce::Drawable::createFromImageData(BinaryData::trash_svg, BinaryData::trash_svgSize),
                      false, tooltip_helper.getToolTipText(multilingual::kBandOff)),
        bypass_button_(base.gui,
                       juce::Drawable::createFromImageData(BinaryData::bypass_svg, BinaryData::bypass_svgSize),
                       true, tooltip_helper.getToolTipText(multilingual::kBandBypass)),
        label_laf_(base.gui),
        freq_label_("", "FREQ"),
        gain_label_("", "GAIN"),
        q_label_("", "Q"),
        pass_scale_button_(base.gui, "SCALE",
                           tooltip_helper.getToolTipText(multilingual::kBandPassScaleOn)),
        left_button_(base.gui,
                     juce::Drawable::createFromImageData(BinaryData::left_arrow_svg, BinaryData::left_arrow_svgSize),
                     false, tooltip_helper.getToolTipText(multilingual::kBandPrev)),
        band_label_("", ""),
        right_button_(base.gui,
                      juce::Drawable::createFromImageData(
                          BinaryData::right_arrow_svg, BinaryData::right_arrow_svgSize),
                      false, tooltip_helper.getToolTipText(multilingual::kBandNext)),
        ftype_box_(zlp::PFilterType::kChoices, base.gui,
                   tooltip_helper.getToolTipText(multilingual::kBandType)),
        slope_box_(juce::StringArray{
                       "6 dB/oct", "12 dB/oct", "24 dB/oct", "36 dB/oct",
                       "48 dB/oct", "72 dB/oct", "96 dB/oct"
                   }, base.gui,
                   tooltip_helper.getToolTipText(multilingual::kBandSlope)),
        stereo_box_(zlp::PLRMode::kChoices, base.gui,
                    tooltip_helper.getToolTipText(multilingual::kBandStereoMode)),
        q_slider_("", base.gui,
                  tooltip_helper.getToolTipText(multilingual::kBandQ), 1.f),
        dynamic_button_(base.gui,
                        juce::Drawable::createFromImageData(BinaryData::dynamic_svg, BinaryData::dynamic_svgSize),
                        true, tooltip_helper.getToolTipText(multilingual::kBandDynamic)),
        max_db_idx_ref_(*p.parameters_NA_.getRawParameterValue(zlstate::PEQMaxDB::kID)),
        freq_slider_("", base.gui,
                     tooltip_helper.getToolTipText(multilingual::kBandFreq), 1.f),
        gain_slider_("", base.gui,
                     tooltip_helper.getToolTipText(multilingual::kBandGain), 1.f),
        pass_scale_slider_("", base.gui,
                           tooltip_helper.getToolTipText(multilingual::kBandPassScale), 1.f) {
        // the background has its own cache, so it is only re-rendered when its own size changes
        control_background_.setBufferedToImage(true);
        addAndMakeVisible(control_background_);

        addAndMakeVisible(close_button_);
        close_button_.getButton().onClick = [this]() {
            if (const auto c_band = base_.getSelectedBand(); c_band < zlp::kBandNum) {
                band_helper::turnOffBand(p_ref_, c_band, base_.getSelectedBandSet());
                const auto band1 = band_helper::findClosestBand<true>(p_ref_, c_band);
                const auto band2 = band_helper::findClosestBand<false>(p_ref_, c_band);
                if (band1 < zlp::kBandNum) {
                    base_.setSelectedBand(band1);
                } else if (band2 < zlp::kBandNum) {
                    base_.setSelectedBand(band2);
                } else {
                    base_.setSelectedBand(zlp::kBandNum);
                }
            }
        };

        bypass_button_.setImageAlpha(.5f, .75f, 1.f, 1.f);
        addAndMakeVisible(bypass_button_);
        bypass_button_.getButton().onClick = [this]() {
            if (const auto c_band = base_.getSelectedBand(); c_band < zlp::kBandNum) {
                updateValue(p_ref_.parameters_.getParameter(zlp::PFilterStatus::kID + std::to_string(c_band)),
                            bypass_button_.getToggleState() ? 1.f : .5f);
            }
        };

        label_laf_.setFontScale(1.5f);
        for (auto& l : {&freq_label_, &gain_label_, &q_label_}) {
            l->setLookAndFeel(&label_laf_);
            l->setJustificationType(juce::Justification::centred);
            l->setInterceptsMouseClicks(false, false);
            addAndMakeVisible(l);
        }

        pass_scale_button_.getButton().setClickingTogglesState(true);
        pass_scale_button_.getLAF().setFontScale(1.5f);
        pass_scale_button_.getLAF().setJustification(juce::Justification::centred);
        addChildComponent(pass_scale_button_);

        addAndMakeVisible(left_button_);
        left_button_.getButton().onClick = [this]() {
            const auto c_band = base_.getSelectedBand();
            const auto next_band = band_helper::findClosestBand<false>(p_ref_, c_band);
            if (next_band < zlp::kBandNum) {
                base_.setSelectedBand(next_band);
            }
        };

        band_label_.setLookAndFeel(&label_laf_);
        band_label_.setJustificationType(juce::Justification::centred);
        band_label_.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(band_label_);

        addAndMakeVisible(right_button_);
        right_button_.getButton().onClick = [this]() {
            const auto c_band = base_.getSelectedBand();
            const auto next_band = band_helper::findClosestBand<true>(p_ref_, c_band);
            if (next_band < zlp::kBandNum) {
                base_.setSelectedBand(next_band);
            }
        };

        const auto popup_option = juce::PopupMenu::Options().withPreferredPopupDirection(
            juce::PopupMenu::Options::PopupDirection::upwards);
        const auto box_alignment = combobox_helper::getAlignment(base_.gui.getComboboxAlignment());
        ftype_box_.getLAF().setItemAlignment(box_alignment);
        stereo_box_.getLAF().setItemAlignment(box_alignment);
        slope_box_.getLAF().setAlignment(zlgui::combobox::Alignment::kRight);
        for (auto& box : {&ftype_box_, &slope_box_, &stereo_box_}) {
            box->setScrollEnabled(true);
            box->getLAF().setOption(popup_option);
            addAndMakeVisible(box);
        }
        ftype_box_.getBox().onChange = [this]() {
            const auto ftype = ftype_box_.getBox().getSelectedItemIndex();
            if (band_helper::isSlope6Disabled(ftype) && slope_box_.getBox().getSelectedId() == 1) {
                slope_box_.getBox().setSelectedId(2, juce::sendNotificationSync);
            }
            if (!band_helper::isGainFilterType(ftype) && dynamic_button_.getToggleState()) {
                dynamic_button_.getButton().setToggleState(false, juce::sendNotificationSync);
            }
        };

        dynamic_button_.setImageAlpha(.5f, .75f, 1.f, 1.f);
        addAndMakeVisible(dynamic_button_);
        dynamic_button_.getButton().onClick = [this]() {
            if (const auto c_band = base_.getSelectedBand(); c_band < zlp::kBandNum) {
                const auto max_idx = std::round(p_ref_.parameters_NA_.getRawParameterValue(
                    zlstate::PEQMaxDB::kID)->load(std::memory_order::relaxed));
                band_helper::turnOnOffDynamic(p_ref_, c_band, dynamic_button_.getToggleState(),
                                              base_.getCurveDBScale(static_cast<size_t>(max_idx)));
            }
            if (!dynamic_button_.getToggleState() && base_.getSoloWholeIdx() < 2 * zlp::kBandNum) {
                base_.setSoloWholeIdx(2 * zlp::kBandNum);
            }
        };

        freq_slider_.permitted_characters_ = "-0123456789.kK#ABCDEFGabcdefg";
        freq_slider_.string_formatter_ = freq_note::getFrequencyFromNote;
        if (base_.gui.getValueStyle() == zlgui::ValueStyle::kNormal) {
            freq_slider_.setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {3, 2, 1, 0, 1, 0}});
        } else {
            freq_slider_.setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {2, 1, 0, 0, 1, 0}});
        }
        addAndMakeVisible(freq_slider_);

        gain_slider_.setShowSlider2(false);
        if (base_.gui.getValueStyle() == zlgui::ValueStyle::kNormal) {
            gain_slider_.setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {2, 2, 1, 0, 1, 0}});
        } else {
            gain_slider_.setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {1, 1, 0, 0, 1, 0}});
        }
        addAndMakeVisible(gain_slider_);

        if (base_.gui.getValueStyle() == zlgui::ValueStyle::kNormal) {
            q_slider_.setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {3, 2, 1, 0, 1, 0}});
        } else {
            q_slider_.setValueToText(zlgui::ValueToText{zlgui::ValueToText::KiloMode::k10K, {2, 1, 0, 0, 1, 0}});
        }
        addAndMakeVisible(q_slider_);

        pass_scale_slider_.setEditable(false);
        addChildComponent(pass_scale_slider_);

        setInterceptsMouseClicks(false, true);
    }

    LeftControlPanel::~LeftControlPanel() = default;

    int LeftControlPanel::getIdealWidth() const {
        const auto font_size = base_.gui.getFontSize();
        const auto slider_width = getSliderWidth(font_size);
        const auto button_height = getButtonSize(font_size);
        const auto padding = getPaddingSize(font_size);

        return 6 * padding + 2 * (padding / 2) + 4 * slider_width + button_height;
    }

    void LeftControlPanel::resized() {
        const auto font_size = base_.gui.getFontSize();
        const auto slider_width = getSliderWidth(font_size);
        const auto button_height = getButtonSize(font_size);
        const auto box_height = getBoxHeight(font_size);
        const auto padding = getPaddingSize(font_size);
        const auto edge_indent = static_cast<int>(std::round(font_size * .165f));

        auto bound = getLocalBounds();
        control_background_.setBounds(bound);
        bound.reduce(padding + padding / 2, padding);

        // top row: bypass, band selector, labels, close
        auto top_bound = bound.removeFromTop(button_height);
        close_button_.setBounds(top_bound.removeFromRight(button_height));
        top_bound.removeFromRight(padding);
        q_label_.setBounds(top_bound.removeFromRight(slider_width));
        top_bound.removeFromRight(padding);
        gain_label_.setBounds(top_bound.removeFromRight(slider_width));
        pass_scale_button_.setBounds(gain_label_.getBounds());
        top_bound.removeFromRight(padding);
        freq_label_.setBounds(top_bound.removeFromRight(slider_width));
        top_bound.removeFromRight(padding);
        bypass_button_.setBounds(top_bound.removeFromLeft(button_height));
        top_bound.removeFromLeft(padding);

        const auto arrow_width = top_bound.getHeight() / 2;
        band_label_.setBounds(top_bound);
        right_button_.setBounds(top_bound.removeFromRight(arrow_width));
        right_button_.getButton().setEdgeIndent(edge_indent);
        left_button_.setBounds(top_bound.removeFromLeft(arrow_width));
        left_button_.getButton().setEdgeIndent(edge_indent);

        // main row: boxes, freq, gain / pass scale, q, dynamic
        dynamic_button_.setBounds(bound.removeFromRight(button_height));
        dynamic_button_.getButton().setEdgeIndent(edge_indent);
        bound.removeFromRight(padding);
        q_slider_.setBounds(bound.removeFromRight(slider_width));
        bound.removeFromRight(padding);
        gain_slider_.setBounds(bound.removeFromRight(slider_width));
        pass_scale_slider_.setBounds(gain_slider_.getBounds());
        bound.removeFromRight(padding);
        freq_slider_.setBounds(bound.removeFromRight(slider_width));
        bound.removeFromRight(padding);

        const auto h_padding = (bound.getHeight() - 3 * box_height) / 3;
        stereo_box_.setBounds(bound.removeFromBottom(box_height));
        bound.removeFromBottom(h_padding);
        slope_box_.setBounds(bound.removeFromBottom(box_height));
        bound.removeFromBottom(h_padding);
        ftype_box_.setBounds(bound.removeFromBottom(box_height));

        const auto dragging_distance = getSliderDraggingDistance(font_size);
        freq_slider_.setMouseDragSensitivity(dragging_distance);
        pass_scale_slider_.setMouseDragSensitivity(dragging_distance);
        q_slider_.setMouseDragSensitivity(dragging_distance);
        updateGainSliderDraggingDistance();
    }

    void LeftControlPanel::repaintCallBackSlow() {
        updater_.updateComponents();
        if (ftype_ptr_ != nullptr && slope_ptr_ != nullptr && dynamic_on_ptr_ != nullptr) {
            const auto ftype = static_cast<int>(std::round(ftype_ptr_->load(std::memory_order::relaxed)));
            band_helper::updateSlopeBox(slope_box_.getBox(), *slope_ptr_, band_helper::isSlope6Disabled(ftype));
            const auto slope = slope_box_.getBox().getSelectedItemIndex();
            const auto gain_enabled = band_helper::isGainFilterType(ftype);

            if (ftype != c_ftype_ || c_slope_ != slope) {
                c_ftype_ = ftype;
                c_slope_ = slope;
                enableGain(gain_enabled);

                const auto show_pass_scale = (ftype == static_cast<int>(zldsp::filter::kLowPass))
                    || (ftype == static_cast<int>(zldsp::filter::kHighPass));
                gain_slider_.setVisible(!show_pass_scale);
                pass_scale_slider_.setVisible(show_pass_scale);
                showPassScale(show_pass_scale);

                const auto slope_enabled = (c_ftype_ != zldsp::filter::kFlatTilt)
                    && (c_ftype_ != zldsp::filter::kFlatGain);
                enableSlope(slope_enabled);
                enableQ(slope_enabled && c_slope_ != 0);
            }
            const auto dynamic_active = gain_enabled && dynamic_on_ptr_->load(std::memory_order::relaxed) > .5f;
            dynamic_button_.getButton().setToggleState(dynamic_active, juce::dontSendNotification);
            if (dynamic_active != dynamic_on_) {
                dynamic_on_ = dynamic_active;
                gain_slider_.setShowSlider2(dynamic_on_);
                updateGainSliderComponentID();
            }
        }
        if (pass_scale_on_ptr_ != nullptr) {
            pass_scale_slider_.setEditable(pass_scale_on_ptr_->load(std::memory_order::relaxed) > .5f);
        }
        const auto max_db_idx = max_db_idx_ref_.load(std::memory_order::relaxed);
        if (std::abs(max_db_idx - c_max_db_idx_) > .1f) {
            c_max_db_idx_ = max_db_idx;
            updateGainSliderDraggingDistance();
        }
        if (filter_status_ptr_ != nullptr) {
            const auto filter_on = filter_status_ptr_->load(std::memory_order::relaxed) > 1.5f;
            if (filter_on != bypass_button_.getToggleState()) {
                bypass_button_.getButton().setToggleState(filter_on, juce::dontSendNotification);
            }
        }
    }

    void LeftControlPanel::updateBand() {
        if (base_.getSelectedBand() < zlp::kBandNum) {
            const auto band_s = std::to_string(base_.getSelectedBand());
            updateFreqMax(freq_max_);
            gain_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                gain_slider_.getSlider1(), p_ref_.parameters_, zlp::PGain::kID + band_s, updater_);
            target_gain_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                gain_slider_.getSlider2(), p_ref_.parameters_, zlp::PTargetGain::kID + band_s, updater_);
            pass_scale_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                pass_scale_slider_.getSlider1(), p_ref_.parameters_, zlp::PPassScaleV::kID + band_s, updater_);
            pass_scale_slider_.setComponentID(zlp::PPassScaleV::kID + band_s);
            pass_scale_slider_.visibilityChanged();
            pass_scale_on_ptr_ = p_ref_.parameters_.getRawParameterValue(zlp::PPassScaleON::kID + band_s);
            updateGainSliderComponentID();
            gain_slider_.visibilityChanged();
            ftype_ptr_ = p_ref_.parameters_.getRawParameterValue(zlp::PFilterType::kID + band_s);
            slope_ptr_ = p_ref_.parameters_.getRawParameterValue(zlp::POrder::kID + band_s);

            ftype_attachment_ = std::make_unique<zlgui::attachment::ComboBoxAttachment<true>>(
                ftype_box_.getBox(), p_ref_.parameters_, zlp::PFilterType::kID + band_s, updater_,
                juce::dontSendNotification);
            slope_attachment_ = std::make_unique<zlgui::attachment::ComboBoxAttachment<true>>(
                slope_box_.getBox(), p_ref_.parameters_, zlp::POrder::kID + band_s, updater_,
                juce::dontSendNotification);
            stereo_attachment_ = std::make_unique<zlgui::attachment::ComboBoxAttachment<true>>(
                stereo_box_.getBox(), p_ref_.parameters_, zlp::PLRMode::kID + band_s, updater_);
            q_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                q_slider_.getSlider1(), p_ref_.parameters_, zlp::PQ::kID + band_s, updater_);
            q_slider_.setComponentID(zlp::PQ::kID + band_s);
            q_slider_.visibilityChanged();
            dynamic_on_ptr_ = p_ref_.parameters_.getRawParameterValue(zlp::PDynamicON::kID + band_s);
            dynamic_attachment_ = std::make_unique<zlgui::attachment::ButtonAttachment<true>>(
                dynamic_button_.getButton(), p_ref_.parameters_, zlp::PDynamicON::kID + band_s, updater_,
                juce::dontSendNotification);
            pass_scale_button_attachment_ = std::make_unique<zlgui::attachment::ButtonAttachment<true>>(
                pass_scale_button_.getButton(), p_ref_.parameters_, zlp::PPassScaleON::kID + band_s, updater_,
                juce::dontSendNotification);
            pass_scale_button_.getButton().setComponentID(zlp::PPassScaleON::kID + band_s);
            band_label_.setText(band_s, juce::dontSendNotification);
            filter_status_ptr_ = p_ref_.parameters_.getRawParameterValue(zlp::PFilterStatus::kID + band_s);
        } else {
            freq_attachment_.reset();
            gain_attachment_.reset();
            target_gain_attachment_.reset();
            pass_scale_attachment_.reset();
            pass_scale_on_ptr_ = nullptr;
            ftype_ptr_ = nullptr;
            slope_ptr_ = nullptr;

            ftype_attachment_.reset();
            slope_attachment_.reset();
            stereo_attachment_.reset();
            q_attachment_.reset();
            dynamic_on_ptr_ = nullptr;
            dynamic_attachment_.reset();
            pass_scale_button_attachment_.reset();
            band_label_.setText("", juce::dontSendNotification);
            filter_status_ptr_ = nullptr;
        }
    }

    void LeftControlPanel::updateFreqMax(const double freq_max) {
        freq_max_ = freq_max;
        if (base_.getSelectedBand() < zlp::kBandNum) {
            freq_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                freq_slider_.getSlider1(), p_ref_.parameters_,
                zlp::PFreq::kID + std::to_string(base_.getSelectedBand()),
                zlp::getLogMidRange(10.0, freq_max, 1000.0, 0.1),
                updater_);
            freq_slider_.setComponentID(zlp::PFreq::kID + std::to_string(base_.getSelectedBand()));
            freq_slider_.visibilityChanged();
        } else {
            freq_attachment_.reset();
        }
    }

    void LeftControlPanel::enableSlope(const bool f) {
        slope_box_.setEditable(f);
    }

    void LeftControlPanel::enableGain(const bool f) {
        gain_slider_.setEditable(f);
        dynamic_button_.setEnabled(f);
        dynamic_button_.setInterceptsMouseClicks(false, f);
        gain_label_.setAlpha(f ? 1.f : .5f);
    }

    void LeftControlPanel::enableQ(const bool f) {
        q_slider_.setEditable(f);
        q_label_.setAlpha(f ? 1.f : .5f);
    }

    void LeftControlPanel::showPassScale(const bool f) {
        gain_label_.setVisible(!f);
        pass_scale_button_.setVisible(f);
    }

    void LeftControlPanel::updateGainSliderDraggingDistance() {
        const auto font_size = base_.gui.getFontSize();
        if (c_max_db_idx_ < .5f) {
            gain_slider_.setMouseDragSensitivity(
                static_cast<int>(std::round(5.f * font_size * kSliderDraggingDistanceScale)));
        } else if (c_max_db_idx_ < 1.5f) {
            gain_slider_.setMouseDragSensitivity(
                static_cast<int>(std::round(2.5f * font_size * kSliderDraggingDistanceScale)));
        } else {
            gain_slider_.setMouseDragSensitivity(
                static_cast<int>(std::round(font_size * kSliderDraggingDistanceScale)));
        }
    }

    void LeftControlPanel::updateGainSliderComponentID() {
        const auto band = base_.getSelectedBand();
        if (band < zlp::kBandNum && !dynamic_on_) {
            gain_slider_.setComponentID(zlp::PGain::kID + std::to_string(band));
        } else {
            gain_slider_.setComponentID("");
        }
    }
}
