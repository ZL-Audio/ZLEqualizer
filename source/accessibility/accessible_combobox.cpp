// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY

#include "accessible_widgets.hpp"

#include <cmath>

namespace zlaccessibility {
    AccessibleComboBox::AccessibleComboBox() {
        setWantsKeyboardFocus(true);
        setInterceptsMouseClicks(false, false);
        setScrollWheelEnabled(false);
        setHelpText("Use the arrow keys to change the selection. Press Return to cycle through choices.");
    }

    bool AccessibleComboBox::selectFrom(int index, const int direction) {
        const auto count = getNumItems();
        for (; juce::isPositiveAndBelow(index, count); index += direction) {
            if (isItemEnabled(getItemId(index))) {
                setSelectedItemIndex(index, juce::sendNotificationSync);
                return true;
            }
        }
        return false;
    }

    void AccessibleComboBox::cycle() {
        if (isEnabled() && !selectFrom(getSelectedItemIndex() + 1, 1)) {
            selectFrom(0, 1);
        }
    }

    bool AccessibleComboBox::keyPressed(const juce::KeyPress& key) {
        if (!isEnabled()) {
            return false;
        }
        if (key == juce::KeyPress::returnKey) {
            cycle();
        } else if (key == juce::KeyPress::upKey || key == juce::KeyPress::leftKey) {
            selectFrom(getSelectedItemIndex() - 1, -1);
        } else if (key == juce::KeyPress::downKey || key == juce::KeyPress::rightKey) {
            selectFrom(getSelectedItemIndex() + 1, 1);
        } else if (key == juce::KeyPress::homeKey) {
            selectFrom(0, 1);
        } else if (key == juce::KeyPress::endKey) {
            selectFrom(getNumItems() - 1, -1);
        } else {
            return false;
        }
        return true;
    }

    /**
     * expose zero-based indices for stepping and item labels for speech
     */
    class AccessibleComboBox::ValueInterface final : public juce::AccessibilityValueInterface {
    public:
        explicit ValueInterface(AccessibleComboBox& box) : box_(box) {}

        bool isReadOnly() const override { return !box_.isEnabled() || box_.getNumItems() == 0; }

        double getCurrentValue() const override { return box_.getSelectedItemIndex(); }

        juce::String getCurrentValueAsString() const override { return box_.getText(); }

        AccessibleValueRange getRange() const override {
            const auto count = box_.getNumItems();
            return count > 1 ? AccessibleValueRange{{0.0, static_cast<double>(count - 1)}, 1.0}
                             : AccessibleValueRange{};
        }

        /**
         * skip disabled items in the direction of the requested change
         * @param value the requested item index
         */
        void setValue(const double value) override {
            if (isReadOnly() || !box_.isShowing() || !std::isfinite(value)
                || value < 0.0 || value >= box_.getNumItems()) {
                return;
            }
            const auto index = juce::roundToInt(value);
            box_.selectFrom(index, index < box_.getSelectedItemIndex() ? -1 : 1);
        }

        /**
         * @param value the label of an enabled item, matched without regard to case
         */
        void setValueAsString(const juce::String& value) override {
            if (isReadOnly() || !box_.isShowing()) {
                return;
            }
            for (int i = 0; i < box_.getNumItems(); ++i) {
                if (box_.isItemEnabled(box_.getItemId(i)) && box_.getItemText(i).equalsIgnoreCase(value)) {
                    box_.setSelectedItemIndex(i, juce::sendNotificationSync);
                    return;
                }
            }
        }

    private:
        AccessibleComboBox& box_;
    };

    std::unique_ptr<juce::AccessibilityHandler> AccessibleComboBox::createAccessibilityHandler() {
        return std::make_unique<juce::AccessibilityHandler>(
            *this, juce::AccessibilityRole::comboBox,
            juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this]() {
                if (isShowing()) {
                    cycle();
                }
            }),
            juce::AccessibilityHandler::Interfaces{std::make_unique<ValueInterface>(*this)});
    }
}

#endif
