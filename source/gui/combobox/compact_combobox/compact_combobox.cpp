// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "compact_combobox.hpp"

#include <utility>

namespace zlgui::combobox {
    namespace {
        template <typename Item>
        void setPopupItemTooltip(Item& item, const juce::String& tooltip) {
            if constexpr (requires { item.tooltipText = tooltip; }) {
                item.tooltipText = tooltip;
            } else {
                juce::ignoreUnused(item, tooltip);
            }
        }
    }

    CompactCombobox::CompactCombobox(const juce::StringArray& choices,
                                     UIBase& base, const juce::String& tooltip_text,
                                     const std::vector<juce::String>& item_labels) :
        base_(base),
        box_laf_(base) {
        if (item_labels.size() < static_cast<size_t>(choices.size())) {
            combo_box_.addItemList(choices, 1);
        } else {
            const auto menu = combo_box_.getRootMenu();
            for (int i = 0; i < choices.size(); ++i) {
                juce::PopupMenu::Item item;
                item.itemID = i + 1;
                item.text = choices[i];
                setPopupItemTooltip(item, item_labels[static_cast<size_t>(i)]);
                item.isEnabled = true;
                item.isTicked = false;
                menu->addItem(std::move(item));
            }
        }

        combo_box_.setScrollWheelEnabled(false);
        combo_box_.setInterceptsMouseClicks(false, false);
        combo_box_.setLookAndFeel(&box_laf_);
        combo_box_.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(combo_box_);

        setEditable(true);

        if (tooltip_text.length() > 0) {
            SettableTooltipClient::setTooltip(tooltip_text);
        }
    }

    CompactCombobox::CompactCombobox(std::vector<std::unique_ptr<juce::Drawable>> icons,
                                     UIBase& base,
                                     const juce::String& tooltip_text,
                                     const std::vector<juce::String>& item_labels) :
        base_(base),
        box_laf_(base) {
        const auto menu = combo_box_.getRootMenu();
        for (size_t i = 0; i < icons.size(); ++i) {
            juce::PopupMenu::Item item;
            item.itemID = static_cast<int>(i + 1);
            item.text = "";
            if (i < item_labels.size()) {
                setPopupItemTooltip(item, item_labels[i]);
            }
            item.isEnabled = true;
            item.isTicked = false;
            menu->addItem(std::move(item));
        }
        // Keep drawables in the look and feel so JUCE can copy the menu without cloning the icons.
        box_laf_.setItemIcons(std::move(icons));

        combo_box_.setScrollWheelEnabled(false);
        combo_box_.setInterceptsMouseClicks(false, false);
        combo_box_.setLookAndFeel(&box_laf_);
        combo_box_.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(combo_box_);

        setEditable(true);

        if (tooltip_text.length() > 0) {
            SettableTooltipClient::setTooltip(tooltip_text);
        }
    }

    CompactCombobox::~CompactCombobox() {
        combo_box_.setLookAndFeel(nullptr);
    }

    void CompactCombobox::resized() {
        auto bound = getLocalBounds();
        box_laf_.setItemSize(bound.getWidth(), bound.getHeight());
        box_laf_.updateTextWidth(combo_box_);
        combo_box_.setBounds(getLocalBounds());
    }

    void CompactCombobox::mouseUp(const juce::MouseEvent& event) {
        combo_box_.mouseUp(event);
    }

    void CompactCombobox::mouseDown(const juce::MouseEvent& event) {
        combo_box_.mouseDown(event);
    }

    void CompactCombobox::mouseDrag(const juce::MouseEvent& event) {
        combo_box_.mouseDrag(event);
    }

    void CompactCombobox::mouseEnter(const juce::MouseEvent& event) {
        combo_box_.mouseEnter(event);
        box_laf_.setBoxAlpha(1.f);
        combo_box_.repaint();
    }

    void CompactCombobox::mouseExit(const juce::MouseEvent& event) {
        combo_box_.mouseExit(event);
        box_laf_.setBoxAlpha(0.f);
        combo_box_.repaint();
    }

    void CompactCombobox::mouseMove(const juce::MouseEvent& event) {
        combo_box_.mouseMove(event);
    }

    void CompactCombobox::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) {
        if (!is_scroll_enabled_) {
            return;
        }
        if (wheel.deltaY * cumulative_y_ < 0.f) {
            cumulative_y_ = 0.f;
        }
        cumulative_y_ += wheel.deltaY * base_.getSensitivity(kMouseWheelCombobox) * 4.f;
        while (std::abs(cumulative_y_) > 1.f) {
            const auto selected_index = combo_box_.getSelectedItemIndex();
            const auto num_items = combo_box_.getNumItems();
            if (cumulative_y_ > 0) {
                for (int next_index = selected_index + 1; next_index < num_items; next_index++) {
                    if (combo_box_.isItemEnabled(combo_box_.getItemId(next_index))) {
                        combo_box_.setSelectedItemIndex(next_index, juce::sendNotificationSync);
                        break;
                    }
                }
                cumulative_y_ -= 1.f;
            } else {
                for (int next_index = selected_index - 1; next_index >= 0; next_index--) {
                    if (combo_box_.isItemEnabled(combo_box_.getItemId(next_index))) {
                        combo_box_.setSelectedItemIndex(next_index, juce::sendNotificationSync);
                        break;
                    }
                }
                cumulative_y_ += 1.f;
            }
        }
    }
}
