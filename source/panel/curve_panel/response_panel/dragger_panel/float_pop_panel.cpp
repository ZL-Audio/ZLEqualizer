// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "float_pop_panel.hpp"
#include "BinaryData.h"

namespace zlpanel {
    namespace {
        class HalfHeightSpacerItem final : public juce::PopupMenu::CustomComponent {
        public:
            HalfHeightSpacerItem() :
                CustomComponent(false) {
                setInterceptsMouseClicks(false, false);
            }

            void getIdealSize(int& ideal_width, int& ideal_height) override {
                getLookAndFeel().getIdealPopupMenuItemSize("", false, 0, ideal_width, ideal_height);
                ideal_height /= 2;
            }
        };
    }

    FloatPopPanel::FloatPopPanel(PluginProcessor& p, zlgui::UIState& base,
                                 const multilingual::TooltipHelper& tooltip_helper) :
        p_ref_(p), base_(base), updater_(),
        control_background_(base, .25f),
        bypass_button_(base.gui,
                       juce::Drawable::createFromImageData(BinaryData::bypass_svg, BinaryData::bypass_svgSize),
                       true, tooltip_helper.getToolTipText(multilingual::kBandBypass)),
        solo_button_(base.gui,
                     juce::Drawable::createFromImageData(BinaryData::solo_svg, BinaryData::solo_svgSize),
                     true, tooltip_helper.getToolTipText(multilingual::kBandSolo)),
        close_button_(base.gui,
                      juce::Drawable::createFromImageData(BinaryData::trash_svg, BinaryData::trash_svgSize),
                      false, tooltip_helper.getToolTipText(multilingual::kBandOff)),
        ftype_box_([]() -> std::vector<std::unique_ptr<juce::Drawable>> {
            std::vector<std::unique_ptr<juce::Drawable>> icons;
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::peak_svg, BinaryData::peak_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::lowshelf_svg, BinaryData::lowshelf_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::lowpass_svg, BinaryData::lowpass_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::highshelf_svg, BinaryData::highshelf_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::highpass_svg, BinaryData::highpass_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::notch_svg, BinaryData::notch_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::bandpass_svg, BinaryData::bandpass_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::tiltshelf_svg, BinaryData::tiltshelf_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::flatshelf_svg, BinaryData::flatshelf_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::allpass_svg, BinaryData::allpass_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::flatgain_svg, BinaryData::flatgain_svgSize));
            return icons;
        }(), base.gui, tooltip_helper.getToolTipText(multilingual::kBandType), {}),
        lr_box_([]() -> std::vector<std::unique_ptr<juce::Drawable>> {
            std::vector<std::unique_ptr<juce::Drawable>> icons;
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::stereo_svg, BinaryData::stereo_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::left_svg, BinaryData::left_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::right_svg, BinaryData::right_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::mid_svg, BinaryData::mid_svgSize));
            icons.emplace_back(
                juce::Drawable::createFromImageData(BinaryData::side_svg, BinaryData::side_svgSize));
            return icons;
        }(), base.gui, tooltip_helper.getToolTipText(multilingual::kBandStereoMode), {}),
        freq_slider_("", base.gui, tooltip_helper.getToolTipText(multilingual::kBandFreq)) {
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

        solo_button_.setImageAlpha(.5f, .75f, 1.f, 1.f);
        addAndMakeVisible(solo_button_);
        solo_button_.getButton().onClick = [this]() {
            if (solo_button_.getButton().getToggleState()) {
                if (const auto c_band = base_.getSelectedBand(); c_band < zlp::kBandNum) {
                    base_.setSoloWholeIdx(c_band);
                }
            } else {
                base_.setSoloWholeIdx(2 * zlp::kBandNum);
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

        if (auto* ftype_menu = ftype_box_.getBox().getRootMenu(); ftype_menu != nullptr) {
            juce::PopupMenu aligned_menu;
            juce::PopupMenu::Item top_spacer;
            top_spacer.isSeparator = true;
            top_spacer.isEnabled = false;
            top_spacer.customComponent = new HalfHeightSpacerItem();
            aligned_menu.addItem(std::move(top_spacer));

            for (juce::PopupMenu::MenuItemIterator it(*ftype_menu, true); it.next();) {
                auto item = std::move(it.getItem());
                if (item.itemID == 1 || item.itemID == 3 || item.itemID == 5
                    || item.itemID == 7 || item.itemID == 9) {
                    item.shouldBreakAfter = true;
                }
                aligned_menu.addItem(std::move(item));
            }
            *ftype_menu = std::move(aligned_menu);
        }

        const auto popup_option1 = juce::PopupMenu::Options().withPreferredPopupDirection(
            juce::PopupMenu::Options::PopupDirection::upwards);
        ftype_box_.getLAF().setOption(popup_option1);
        addAndMakeVisible(ftype_box_);

        const auto popup_option2 = juce::PopupMenu::Options().withPreferredPopupDirection(
            juce::PopupMenu::Options::PopupDirection::upwards).withMinimumNumColumns(5);
        lr_box_.setScrollEnabled(true);
        lr_box_.getLAF().setOption(popup_option2);
        addAndMakeVisible(lr_box_);

        freq_slider_.setFontScale(1.25f);
        freq_slider_.getSlider().setDraggingEnabled(false);
        freq_slider_.getSlider().setSliderSnapsToMousePosition(false);
        freq_slider_.getSlider().setScrollWheelEnabled(false);
        freq_slider_.permitted_characters_ = "-0123456789.kK#ABCDEFGabcdefg";
        freq_slider_.value_formatter_ = freq_note::getNoteFromFrequency;
        freq_slider_.string_formatter_ = freq_note::getFrequencyFromNote;
        addAndMakeVisible(freq_slider_);

        base_.getSoloWholeIdxTree().addListener(this);
    }

    FloatPopPanel::~FloatPopPanel() {
        base_.getSoloWholeIdxTree().removeListener(this);
    }

    void FloatPopPanel::resized() {
        control_background_.setBounds(getLocalBounds());

        const auto padding = getPaddingSize(base_.gui.getFontSize());
        const auto button_size = getButtonSize(base_.gui.getFontSize());
        auto bound = getLocalBounds().reduced(padding);

        auto top_bound = bound.removeFromTop(button_size);
        bypass_button_.setBounds(top_bound.removeFromLeft(button_size));
        top_bound.removeFromLeft(padding);
        {
            auto t_bound = top_bound.removeFromLeft(button_size);
            t_bound = t_bound.reduced(solo_button_.getButton().getEdgeIndent() / 2);
            ftype_box_.setBounds(t_bound);
        }
        top_bound.removeFromLeft(padding);
        {
            auto t_bound = top_bound.removeFromLeft(button_size);
            t_bound = t_bound.reduced(solo_button_.getButton().getEdgeIndent() / 2);
            lr_box_.setBounds(t_bound);
        }

        auto bottom_bound = bound.removeFromBottom(button_size);
        solo_button_.setBounds(bottom_bound.removeFromLeft(button_size));
        close_button_.setBounds(bottom_bound.removeFromRight(button_size));
        freq_slider_.setBounds(bottom_bound);

        ideal_height_ = static_cast<float>(getIdealHeight());
        ideal_width_ = static_cast<float>(getIdealWidth());
    }

    void FloatPopPanel::updateBand() {
        if (const auto band = base_.getSelectedBand(); band < zlp::kBandNum) {
            const auto band_s = std::to_string(band);
            ftype_ptr_ = p_ref_.parameters_.getRawParameterValue(zlp::PFilterType::kID + band_s);
            ftype_attachment_ = std::make_unique<zlgui::attachment::ComboBoxAttachment<true>>(
                ftype_box_.getBox(), p_ref_.parameters_, zlp::PFilterType::kID + band_s, updater_,
                juce::dontSendNotification);
            ftype_box_.getBox().onChange = [this, band]() {
                band_helper::handleFilterTypeChange(p_ref_, base_, band, c_ftype_,
                                                    ftype_box_.getBox().getSelectedItemIndex());
                repaintCallBackSlow();
            };
            lr_attachment_ = std::make_unique<zlgui::attachment::ComboBoxAttachment<true>>(
                lr_box_.getBox(), p_ref_.parameters_, zlp::PLRMode::kID + band_s, updater_);
            freq_attachment_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
                freq_slider_.getSlider(), p_ref_.parameters_, zlp::PFreq::kID + band_s, updater_);
            freq_slider_.setComponentID(zlp::PFreq::kID + band_s);
            freq_attachment_->updateComponent();
            freq_slider_.updateDisplayValue();
            filter_status_ptr_ = p_ref_.parameters_.getRawParameterValue(zlp::PFilterStatus::kID + band_s);
            repaintCallBackSlow();
        } else {
            ftype_ptr_ = nullptr;
            ftype_attachment_.reset();
            ftype_box_.getBox().onChange = nullptr;
            lr_attachment_.reset();
            freq_attachment_.reset();
            freq_slider_.setComponentID("");
            filter_status_ptr_ = nullptr;
        }
        setVisible(base_.getSelectedBand() < zlp::kBandNum);
    }

    void FloatPopPanel::repaintCallBackSlow() {
        if (filter_status_ptr_ != nullptr && ftype_ptr_ != nullptr) {
            updater_.updateComponents();
            c_ftype_ = static_cast<int>(std::round(ftype_ptr_->load(std::memory_order::relaxed)));
            const auto filter_on = filter_status_ptr_->load(std::memory_order::relaxed) > 1.5f;
            if (filter_on != bypass_button_.getToggleState()) {
                bypass_button_.getButton().setToggleState(filter_on, juce::dontSendNotification);
            }
        }
    }

    int FloatPopPanel::getIdealWidth() const {
        const auto padding = getPaddingSize(base_.gui.getFontSize());
        const auto button_size = getButtonSize(base_.gui.getFontSize());
        return 3 * button_size + 4 * padding;
    }

    int FloatPopPanel::getIdealHeight() const {
        const auto padding = getPaddingSize(base_.gui.getFontSize());
        const auto button_size = getButtonSize(base_.gui.getFontSize());
        return 2 * button_size + 3 * padding;
    }

    void FloatPopPanel::setTargetVisible(const bool is_target_visible) {
        if (is_target_visible != is_target_visible_) {
            is_target_visible_ = is_target_visible;
            updateTransformation();
        }
    }

    void FloatPopPanel::updatePosition(const juce::Point<float> position,
                                       const juce::Point<float> target_position) {
        if (std::abs(position.x - position_.x) > .01f
            || std::abs(position.y - position_.y) > .01f
            || std::abs(target_position.x - target_position_.x) > .01f
            || std::abs(target_position.y - target_position_.y) > .01f) {
            position_ = position;
            target_position_ = target_position;
            updateTransformation();
        }
    }

    void FloatPopPanel::updateFloatingBound(const juce::Rectangle<float> bound) {
        const auto width = ideal_width_;
        const auto height = ideal_height_;
        const auto padding = base_.gui.getFontSize() * kPaddingScale * 1.5f;

        upper_center_ = {width * .5f, -base_.gui.getFontSize()};
        lower_center_ = {width * .5f, height + base_.gui.getFontSize()};
        left_center_ = {-padding, ideal_height_ * .5f};
        right_center_ = {width + padding, ideal_height_ * .5f};

        x_min_ = width * .5f;
        x_mid_ = bound.getWidth() * .5f;
        x_max_ = bound.getWidth() - width * .5f;
        y_min_ = ideal_height_ * .5f;
        y_max_ = bound.getHeight() - height * .5f;
        floating_top_ = bound.getY();
        floating_bottom_ = bound.getBottom();

        y1_ = bound.getHeight() * .25f;
        y2_ = bound.getHeight() * .5f + .5f;
        y3_ = bound.getHeight() * .75f;

        updateTransformation();
    }

    void FloatPopPanel::updateTransformation() {
        const auto place_below = [this]() {
            setTransform(juce::AffineTransform::translation(
                std::clamp(position_.x, x_min_, x_max_) - upper_center_.x,
                position_.y - upper_center_.y));
        };
        const auto place_above = [this]() {
            setTransform(juce::AffineTransform::translation(
                std::clamp(position_.x, x_min_, x_max_) - lower_center_.x,
                position_.y - lower_center_.y));
        };
        const auto place_on_side = [this]() {
            if (position_.x < x_mid_) {
                setTransform(juce::AffineTransform::translation(
                    position_.x - left_center_.x,
                    std::clamp(position_.y, y_min_, y_max_) - left_center_.y));
            } else {
                setTransform(juce::AffineTransform::translation(
                    position_.x - right_center_.x,
                    std::clamp(position_.y, y_min_, y_max_) - right_center_.y));
            }
        };
        const auto place_using_default_rule = [this, &place_below, &place_above]() {
            if (position_.y < y1_ || (position_.y > y2_ && position_.y < y3_)) {
                place_below();
            } else {
                place_above();
            }
        };

        constexpr float target_position_epsilon = 1.f;
        const auto target_y_delta = target_position_.y - position_.y;
        if (!is_target_visible_ || std::abs(target_y_delta) <= target_position_epsilon) {
            place_using_default_rule();
        } else if (target_y_delta < 0.f) {
            const auto popup_bottom = position_.y - upper_center_.y + ideal_height_;
            if (popup_bottom <= floating_bottom_) {
                place_below();
            } else {
                place_on_side();
            }
        } else {
            const auto popup_top = position_.y - lower_center_.y;
            if (popup_top >= floating_top_) {
                place_above();
            } else {
                place_on_side();
            }
        }
    }

    void FloatPopPanel::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) {
        const auto solo_whole_idx = base_.getSoloWholeIdx();
        solo_button_.getButton().setToggleState(solo_whole_idx < zlp::kBandNum, juce::dontSendNotification);
    }
}
