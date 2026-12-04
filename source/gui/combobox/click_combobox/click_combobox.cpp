// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "click_combobox.hpp"

#include <utility>

namespace zlgui::combobox {
    ClickCombobox::ClickCombobox(UIBase& base, const std::vector<std::string>& choices,
                                 const juce::String& tooltip_text,
                                 const std::vector<juce::String>& item_labels) :
        base_(base), choice_text_(choices.begin(), choices.end()) {
        if (tooltip_text.length() > 0) {
            SettableTooltipClient::setTooltip(tooltip_text);
        } else if (!choices.empty() && item_labels.size() >= choices.size()) {
            item_labels_ = item_labels;
            SettableTooltipClient::setTooltip(item_labels_[0]);
        }
        for (size_t i = 0; i < choice_text_.size(); ++i) {
            combo_box_.addItem("t", static_cast<int>(i + 1));
        }
        combo_box_.addListener(this);
    }

    ClickCombobox::ClickCombobox(UIBase& base, std::vector<std::unique_ptr<juce::Drawable>> choices,
                                 const juce::String& tooltip_text,
                                 const std::vector<juce::String>& item_labels) :
        base_(base) {
        if (tooltip_text.length() > 0) {
            SettableTooltipClient::setTooltip(tooltip_text);
        } else if (!choices.empty() && item_labels.size() >= choices.size()) {
            item_labels_ = item_labels;
            SettableTooltipClient::setTooltip(item_labels_[0]);
        }
        choice_icons_.reserve(choices.size());
        for (size_t i = 0; i < choices.size(); ++i) {
            choice_icons_.emplace_back(std::move(choices[i]));
            combo_box_.addItem("t", static_cast<int>(i + 1));
        }
        combo_box_.addListener(this);
    }

    ClickCombobox::~ClickCombobox() {
        combo_box_.removeListener(this);
    }

    void ClickCombobox::paint(juce::Graphics& g) {
        const auto selected_index = combo_box_.getSelectedItemIndex();
        if (selected_index < 0) {
            return;
        }
        const auto choice_idx = static_cast<size_t>(selected_index);
        auto bound = getLocalBounds().toFloat();
        bound = bound.withSizeKeepingCentre(bound.getWidth() * width_scale_, bound.getHeight() * height_scale_);
        const auto colour = base_.getTextColour();
        if (choice_idx < choice_text_.size()) {
            g.setColour(colour);
            g.drawText(choice_text_[choice_idx], bound, juce::Justification::centred);
        } else if (choice_idx < choice_icons_.size()) {
            if (const auto* icon = choice_icons_[choice_idx].get(colour)) {
                icon->drawWithin(g, bound, juce::RectanglePlacement::centred, 1.f);
            }
        }
    }

    void ClickCombobox::mouseDown(const juce::MouseEvent&) {
        const auto item_count = combo_box_.getNumItems();
        if (item_count > 0) {
            combo_box_.setSelectedItemIndex((combo_box_.getSelectedItemIndex() + 1) % item_count,
                                            juce::sendNotificationSync);
        }
    }

    void ClickCombobox::setSizeScale(const float width_scale, const float height_scale) {
        width_scale_ = width_scale;
        height_scale_ = height_scale;
    }

    void ClickCombobox::comboBoxChanged(juce::ComboBox*) {
        const auto selected_index = combo_box_.getSelectedItemIndex();
        if (selected_index >= 0 && static_cast<size_t>(selected_index) < item_labels_.size()) {
            SettableTooltipClient::setTooltip(item_labels_[static_cast<size_t>(selected_index)]);
        }
        repaint();
    }
} // zlgui
