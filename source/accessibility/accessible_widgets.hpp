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
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace zlaccessibility {
    /**
     * announce an action result or validation error through the owning layer
     * @param source the layer or one of its descendants
     * @param message the text for the screen reader
     * @param priority the requested announcement priority
     * @param is_current optional check for status messages that can expire before delivery
     * @note on Windows the editor must have focus when queuing and delivering the message
     */
    void announce(juce::Component& source, const juce::String& message,
                  juce::AccessibilityHandler::AnnouncementPriority priority =
                      juce::AccessibilityHandler::AnnouncementPriority::medium,
                  std::function<bool()> is_current = {});

    /**
     * name a group of controls without adding a tab stop for the group itself
     */
    class AccessibleGroup : public juce::Component {
    public:
        /**
         * @param group_title the name announced when entering the group
         */
        explicit AccessibleGroup(const juce::String& group_title) {
            setTitle(group_title);
            setFocusContainerType(FocusContainerType::focusContainer);
            setWantsKeyboardFocus(false);
            setInterceptsMouseClicks(false, false);
        }

        /**
         * give each unpainted child the group's bounds so screen readers can locate it
         */
        void resized() override {
            const auto bounds = getLocalBounds();
            for (auto* child : getChildren()) {
                child->setBounds(bounds);
            }
        }

        /**
         * @return a named group whose children participate in focus traversal
         */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
        }
    };

#if JUCE_WINDOWS
    /**
     * expose the checkbox state and action through the UI Automation Toggle pattern
     * @note omitting JUCE's read-only On/Off value keeps NVDA from announcing "read only"
     */
    class AccessibleToggleButton final : public juce::ToggleButton {
    public:
        /**
         * @return a handler that exposes both press and toggle actions
         */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
            return std::make_unique<Handler>(*this);
        }

    private:
        class Handler final : public juce::AccessibilityHandler {
        public:
            explicit Handler(AccessibleToggleButton& owner) :
                juce::AccessibilityHandler(
                    owner,
                    juce::AccessibilityRole::toggleButton,
                    juce::AccessibilityActions()
                    .addAction(juce::AccessibilityActionType::press, [&owner]() { owner.triggerClick(); })
                    .addAction(juce::AccessibilityActionType::toggle, [&owner]() {
                        if (owner.isEnabled()) {
                            owner.setToggleState(!owner.getToggleState(), juce::sendNotification);
                        }
                    })),
                owner_(owner) {
            }

            juce::AccessibleState getCurrentState() const override {
                const auto state = juce::AccessibilityHandler::getCurrentState().withCheckable();
                return owner_.getToggleState() ? state.withChecked() : state;
            }

        private:
            AccessibleToggleButton& owner_;
        };
    };
#else
    using AccessibleToggleButton = juce::ToggleButton;
#endif

    /**
     * add a keyboard-operable action with matching button text and accessible name
     * @param button the action button to configure
     * @param title the button text and accessible name
     * @param parent the group that contains the button
     */
    inline void setupActionButton(juce::TextButton& button, const juce::String& title, juce::Component& parent) {
        button.setButtonText(title);
        button.setTitle(title);
        button.setWantsKeyboardFocus(true);
        parent.addAndMakeVisible(button);
    }

    /**
     * select enabled items in place while preserving item IDs and parameter attachments
     */
    class AccessibleComboBox final : public juce::ComboBox {
    public:
        /**
         * enable keyboard focus and leave pointer input to the visual controls
         */
        AccessibleComboBox();

        /**
         * step with the arrows, jump with Home or End, and cycle with Return
         * @param key the key press delivered to the control
         * @return true for a handled key, including a step at either limit
         */
        bool keyPressed(const juce::KeyPress& key) override;

        /**
         * suppress the popup because the accessibility control spans the editor
         */
        void showPopup() override {}

        /**
         * @return a handler that speaks the selected label and cycles on press
         */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    private:
        class ValueInterface;

        /**
         * select the first enabled item in the search direction without wrapping
         * @param index the zero-based item index to try first
         * @param direction 1 to search forward or -1 to search backward
         * @return true if an enabled item was found, even if already selected
         */
        bool selectFrom(int index, int direction);

        /**
         * advance to the next enabled item, wrapping at the end
         */
        void cycle();
    };

    /**
     * add a keyboard-operable list of choices with one-based item IDs
     * @param box the combo box to configure
     * @param title the accessible name
     * @param choices the initial items, or an empty list for custom IDs
     * @param parent the group that contains the combo box
     */
    inline void setupComboBox(AccessibleComboBox& box,
                              const juce::String& title,
                              const juce::StringArray& choices,
                              juce::Component& parent) {
        box.setTitle(title);
        box.addItemList(choices, 1);
        parent.addAndMakeVisible(box);
    }

    /**
     * add a keyboard-operable checkbox to a control group
     * @param button the checkbox to configure
     * @param title the button text and accessible name
     * @param parent the group that contains the checkbox
     */
    inline void setupToggle(AccessibleToggleButton& button, const juce::String& title, juce::Component& parent) {
        button.setButtonText(title);
        button.setTitle(title);
        button.setToggleable(true);
        button.setClickingTogglesState(true);
        button.setWantsKeyboardFocus(true);
        parent.addAndMakeVisible(button);
    }
}
