// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "../gui/interface_definitions.hpp"

namespace zlaccessibility {
    /**
     * announce an action result or validation error through the owning layer
     * @param source the layer or one of its descendants
     * @param message the text for the screen reader
     * @param priority the requested announcement priority
     * @note on Windows the editor must have focus when queuing and delivering the message
     */
    void announce(juce::Component& source, const juce::String& message,
                  juce::AccessibilityHandler::AnnouncementPriority priority =
                      juce::AccessibilityHandler::AnnouncementPriority::medium);

    /**
     * units accepted when parsing slider text
     * @note kNormalizedPercent converts 50% to 0.5 and leaves a bare 0.5 unchanged
     */
    enum class UnitKind {
        kUnitless,
        kFrequency,
        kDecibels,
        kMilliseconds,
        kPercent,
        kNormalizedPercent
    };

    /**
     * suppress painting of the keyboard controls over the main panel
     */
    class NoPaintLookAndFeel final : public juce::LookAndFeel_V4 {
    public:
        NoPaintLookAndFeel() {
            setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
            setColour(juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        }

        void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {
        }

        void drawLinearSlider(juce::Graphics&, int, int, int, int, float, float, float,
                              juce::Slider::SliderStyle, juce::Slider&) override {
        }

        void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override {
        }

        void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override {
        }

        void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool, bool) override {
        }

        void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override {
        }

        void drawLabel(juce::Graphics&, juce::Label&) override {
        }

        void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool,
                           bool) override {
        }
    };

    /**
     * format a frequency in Hz, switching to kHz at 1000 Hz
     */
    inline juce::String formatFrequency(const double hz) {
        char buf[32];
        if (hz >= 10000.0) {
            std::snprintf(buf, sizeof(buf), "%.1f kHz", hz * 0.001);
        } else if (hz >= 1000.0) {
            std::snprintf(buf, sizeof(buf), "%.2f kHz", hz * 0.001);
        } else {
            std::snprintf(buf, sizeof(buf), "%.1f Hz", hz);
        }
        return {buf};
    }

    /**
     * include the gain sign unless the value rounds to zero
     */
    inline juce::String formatSignedDecibels(const double db) {
        char buf[32];
        if (std::abs(db) < 0.05) {
            return "0.0 dB";
        }
        std::snprintf(buf, sizeof(buf), "%+.1f dB", db);
        return {buf};
    }

    /**
     * format a level in dB without a leading plus sign or negative zero
     */
    inline juce::String formatDecibels(const double db) {
        char buf[32];
        if (std::abs(db) < 0.05) {
            return "0.0 dB";
        }
        std::snprintf(buf, sizeof(buf), "%.1f dB", db);
        return {buf};
    }

    /**
     * retain more decimal places for small Q values
     */
    inline juce::String formatQ(const double q) {
        char buf[32];
        if (q < 1.0) {
            std::snprintf(buf, sizeof(buf), "%.3f", q);
        } else if (q < 10.0) {
            std::snprintf(buf, sizeof(buf), "%.2f", q);
        } else {
            std::snprintf(buf, sizeof(buf), "%.1f", q);
        }
        return {buf};
    }

    /**
     * format a duration in milliseconds, switching to seconds at 1000 ms
     */
    inline juce::String formatMilliseconds(const double ms) {
        char buf[32];
        if (ms >= 1000.0) {
            std::snprintf(buf, sizeof(buf), "%.2f s", ms * 0.001);
        } else {
            std::snprintf(buf, sizeof(buf), "%.1f ms", ms);
        }
        return {buf};
    }

    /**
     * format a percentage with at most one decimal place
     * @param pct the value in percentage points
     */
    inline juce::String formatPercent(const double pct) {
        char buf[32];
        if (std::abs(pct - std::round(pct)) < 0.05) {
            std::snprintf(buf, sizeof(buf), "%.0f%%", std::round(pct));
        } else {
            std::snprintf(buf, sizeof(buf), "%.1f%%", pct);
        }
        return {buf};
    }

    /**
     * parse a slider value and convert any unit suffix before range snapping
     * @param raw_text the text entered by the user or an accessibility client
     * @param unit_kind the slider's native unit and supported suffixes
     * @param custom_parser an optional parser for special input such as note names, tried first
     * @return the value in slider units, or std::nullopt for invalid input
     */
    inline std::optional<double> parseValidatedNumber(
        const juce::String& raw_text,
        const UnitKind unit_kind = UnitKind::kUnitless,
        const std::function<std::optional<double>(const std::string&)>& custom_parser = nullptr) {
        const auto trimmed = raw_text.trim();
        if (trimmed.isEmpty()) {
            return std::nullopt;
        }
        if (custom_parser) {
            if (const auto custom_val = custom_parser(trimmed.toStdString());
                custom_val.has_value() && std::isfinite(*custom_val)) {
                return custom_val;
            }
        }
        const auto std_text = trimmed.toStdString();
        char* end_ptr = nullptr;
        const double value = std::strtod(std_text.c_str(), &end_ptr);
        if (end_ptr == std_text.c_str() || !std::isfinite(value)) {
            return std::nullopt;
        }
        const auto suffix = juce::String(end_ptr).trim().toLowerCase();
        switch (unit_kind) {
        case UnitKind::kUnitless:
            return suffix.isEmpty() ? std::optional<double>{value} : std::nullopt;
        case UnitKind::kFrequency:
            if (suffix.isEmpty() || suffix == "hz") {
                return value;
            }
            if (suffix == "k" || suffix == "khz") {
                return value * 1000.0;
            }
            return std::nullopt;
        case UnitKind::kDecibels:
            return (suffix.isEmpty() || suffix == "db") ? std::optional<double>{value} : std::nullopt;
        case UnitKind::kMilliseconds:
            if (suffix.isEmpty() || suffix == "ms") {
                return value;
            }
            if (suffix == "s" || suffix == "sec" || suffix == "secs") {
                return value * 1000.0;
            }
            return std::nullopt;
        case UnitKind::kPercent:
            return (suffix.isEmpty() || suffix == "%") ? std::optional<double>{value} : std::nullopt;
        case UnitKind::kNormalizedPercent:
            if (suffix == "%") {
                return value * 0.01;
            }
            if (suffix.isEmpty()) {
                return value;
            }
            return std::nullopt;
        }
        return std::nullopt;
    }

    /**
     * name a group of controls without adding a tab stop for the group itself
     */
    class AccessibleGroup final : public juce::Component {
    public:
        explicit AccessibleGroup(const juce::String& group_title) {
            setTitle(group_title);
            setFocusContainerType(FocusContainerType::focusContainer);
            setWantsKeyboardFocus(false);
            setInterceptsMouseClicks(false, false);
        }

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

    /**
     * display focus feedback, temporary messages and the active slider's text editor
     * above the main panel without adding a focus stop
     */
    class AccessibleOverlayHost final : public juce::Component,
                                        private juce::Timer {
    public:
        explicit AccessibleOverlayHost(zlgui::UIBase& base) :
            base_(base) {
            setInterceptsMouseClicks(false, true);
            setAccessible(true);
            setWantsKeyboardFocus(false);
        }

        ~AccessibleOverlayHost() override {
            stopTimer();
        }

        /**
         * dismiss the status message when the banner changes to a new nonempty label
         * @param text the focused control and its context, or an empty string to clear the banner
         */
        void setFocusBannerText(const juce::String& text) {
            if (focus_banner_text_ != text) {
                focus_banner_text_ = text;
                if (status_message_.isNotEmpty() && !text.isEmpty()) {
                    status_message_.clear();
                    stopTimer();
                }
                repaint();
            }
        }

        /**
         * temporarily replace the focus banner with a status message
         * @param message the text to display, or an empty string to clear it
         * @param duration_ms the time in milliseconds before the message expires
         */
        void showStatusMessage(const juce::String& message, const int duration_ms = 2500) {
            status_message_ = message;
            if (status_message_.isNotEmpty()) {
                startTimer(duration_ms);
            } else {
                stopTimer();
            }
            repaint();
        }

        /**
         * style and position a text editor owned by the active slider
         * @param editor the editor to attach until unmountEditor() is called
         */
        void mountEditor(juce::TextEditor& editor) {
            status_message_.clear();
            stopTimer();
            active_editor_ = &editor;
            const auto font_size = std::max(12.f, base_.getFontSize() * 1.4f);
            editor.setFont(juce::FontOptions{font_size});
            editor.setColour(juce::TextEditor::backgroundColourId, base_.getBackgroundColour().withAlpha(.95f));
            editor.setColour(juce::TextEditor::textColourId, base_.getTextColour());
            editor.setColour(juce::TextEditor::outlineColourId, base_.getTextColour().withAlpha(.45f));
            editor.setColour(juce::TextEditor::focusedOutlineColourId, base_.getTextColour().withAlpha(.85f));
            editor.setColour(juce::TextEditor::highlightColourId, base_.getTextColour().withAlpha(.25f));
            editor.setColour(juce::TextEditor::highlightedTextColourId, base_.getTextColour());
            editor.setJustification(juce::Justification::centred);
            addAndMakeVisible(editor);
            layoutActiveEditor();
            repaint();
        }

        /**
         * detach a text editor before its slider destroys it
         * @param editor the editor previously passed to mountEditor()
         */
        void unmountEditor(juce::TextEditor& editor) {
            if (active_editor_ == &editor) {
                active_editor_ = nullptr;
            }
            removeChildComponent(&editor);
            repaint();
        }

        void resized() override {
            layoutActiveEditor();
        }

        void paint(juce::Graphics& g) override {
            if (focus_banner_text_.isEmpty() && status_message_.isEmpty() && active_editor_ == nullptr) {
                return;
            }
            const auto font_size = std::max(11.f, base_.getFontSize() * 1.25f);
            const auto padding = std::max(6, juce::roundToInt(font_size * 0.5f));
            const auto pill_height = std::max(24, juce::roundToInt(font_size * 2.0f));
            const auto label_text = active_editor_ != nullptr
                ? ("Edit " + active_editor_->getTitle())
                : (status_message_.isNotEmpty() ? status_message_ : focus_banner_text_);
            const juce::Font font{juce::FontOptions{font_size}};
            const auto text_w = juce::roundToInt(juce::GlyphArrangement::getStringWidth(font, label_text));
            const auto pill_w = std::min(getWidth() - 2 * padding, text_w + 4 * padding);
            const auto pill_bounds = juce::Rectangle<int>(
                (getWidth() - pill_w) / 2,
                padding,
                std::max(1, pill_w),
                pill_height).toFloat();

            g.setColour(base_.getBackgroundColour().withAlpha(.92f));
            g.fillRoundedRectangle(pill_bounds, font_size * 0.4f);
            g.setColour(base_.getTextColour().withAlpha(.55f));
            g.drawRoundedRectangle(pill_bounds, font_size * 0.4f, 1.f);
            g.setColour(base_.getTextColour());
            g.setFont(font);
            g.drawFittedText(label_text, pill_bounds.toNearestInt().reduced(padding, 0),
                             juce::Justification::centred, 1);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::ignored);
        }

    private:
        zlgui::UIBase& base_;
        juce::Component::SafePointer<juce::TextEditor> active_editor_;
        juce::String focus_banner_text_;
        juce::String status_message_;

        void timerCallback() override {
            stopTimer();
            status_message_.clear();
            repaint();
        }

        void layoutActiveEditor() {
            if (active_editor_ == nullptr || getLocalBounds().isEmpty()) {
                return;
            }
            const auto font_size = std::max(12.f, base_.getFontSize() * 1.4f);
            const auto editor_w = std::min(getWidth() - 24, std::max(160, juce::roundToInt(font_size * 12.f)));
            const auto editor_h = std::max(28, juce::roundToInt(font_size * 2.1f));
            const auto top_y = std::max(36, juce::roundToInt(font_size * 3.0f));
            active_editor_->setBounds((getWidth() - editor_w) / 2, top_y, editor_w, editor_h);
        }
    };

    /**
     * support keyboard adjustments, screen reader actions and exact text entry
     * through the same slider and parameter attachment
     */
    class AccessibleSlider final : public juce::Slider,
                                   private juce::TextEditor::Listener,
                                   private juce::ComponentListener {
    public:
        /**
         * create a slider with an optional unit for text entry
         * @param title the accessible name shared by the slider and its text editor
         * @param unit_kind the unit used to interpret typed values
         */
        explicit AccessibleSlider(const juce::String& title = "",
                                  const UnitKind unit_kind = UnitKind::kUnitless) :
            unit_kind_(unit_kind),
            editor_key_interceptor_(*this) {
            setSliderStyle(juce::Slider::LinearHorizontal);
            setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
            setScrollWheelEnabled(false);
            setDoubleClickReturnValue(true, 0.0);
            setWantsKeyboardFocus(true);
            setTitle(title);
        }

        ~AccessibleSlider() override {
            closeTextEditor(false, false);
        }

        /**
         * change how the slider interprets typed values without changing its display format
         * @param unit_kind the unit for subsequent text edits
         */
        void setUnitKind(const UnitKind unit_kind) {
            unit_kind_ = unit_kind;
        }

        /**
         * choose where to display the text editor
         * @param host the shared overlay, or nullptr to edit inside the slider
         */
        void setOverlayHost(AccessibleOverlayHost* host) {
            overlay_host_ = host;
        }

        /**
         * format values for the screen reader, focus banner and text editor
         * @param formatter the conversion from slider units to display text
         */
        void setValueFormatter(std::function<juce::String(double)> formatter) {
            value_formatter_ = std::move(formatter);
        }

        /**
         * accept additional input formats before trying the standard unit parser
         * @param parser a function returning a value in slider units or std::nullopt to fall back
         */
        void setCustomStringParser(std::function<std::optional<double>(const std::string&)> parser) {
            custom_string_parser_ = std::move(parser);
        }

        /**
         * register a callback for edits that change the snapped value
         * @param callback the action to run after the slider notifies its listeners
         */
        void setOnUserEdit(std::function<void()> callback) {
            on_user_edit_ = std::move(callback);
        }

        /**
         * send a single drag gesture when the snapped value changes
         * @param value the requested value in slider units
         */
        void setValueWithGesture(const double value) {
            const auto new_value = getNormalisableRange().snapToLegalValue(value);
            if (!juce::approximatelyEqual(new_value, getValue())) {
                juce::Slider::ScopedDragNotification drag_notification{*this};
                setValue(new_value, juce::sendNotificationSync);
                if (on_user_edit_) {
                    on_user_edit_();
                }
            }
        }

        /**
         * @return the current position in the slider's normalised range [0, 1]
         */
        double getNormalisedValue() const {
            const auto& range = getNormalisableRange();
            if (range.end <= range.start) {
                return 0.0;
            }
            return std::clamp(range.convertTo0to1(getValue()), 0.0, 1.0);
        }

        /**
         * @return the base arrow key step as a fraction of the range, with a minimum of 0.01
         */
        double getNormalisedStep() const {
            const auto& range = getNormalisableRange();
            const auto length = range.end - range.start;
            if (length <= 0.0) {
                return 0.01;
            }
            if (range.interval > 0.0) {
                const auto discrete_step = range.interval / length;
                if (discrete_step >= 0.01) {
                    return std::clamp(discrete_step, 0.01, 1.0);
                }
            }
            return 0.01;
        }

        /**
         * move to a normalised position using the slider's range mapping
         * @param target_proportion the requested position, clamped to [0, 1]
         * @param direction_hint the direction to step if snapping keeps the same value, or zero to stay put
         */
        void setNormalisedValueWithGesture(const double target_proportion, const double direction_hint = 0.0) {
            const auto& range = getNormalisableRange();
            if (range.end <= range.start) {
                return;
            }
            const auto current_value = getValue();
            const auto clamped = std::clamp(target_proportion, 0.0, 1.0);
            auto target_value = range.snapToLegalValue(range.convertFrom0to1(clamped));
            if (juce::approximatelyEqual(target_value, current_value)
                && !juce::approximatelyEqual(direction_hint, 0.0)) {
                const auto interval = range.interval > 0.0 ? range.interval : (range.end - range.start) * 0.001;
                const auto nudged = std::clamp(current_value + (direction_hint > 0.0 ? interval : -interval),
                                               range.start, range.end);
                target_value = range.snapToLegalValue(nudged);
            }
            setValueWithGesture(target_value);
        }

        /**
         * estimate the step near the current position for non-linear ranges
         * @return the increment in slider units reported to accessibility clients
         */
        double getAccessibilityStep() const {
            const auto& range = getNormalisableRange();
            const auto span = range.end - range.start;
            if (span <= 0.0) {
                return 0.0;
            }
            const auto min_step = range.interval > 0.0 ? range.interval : span * 0.001;
            const auto norm_step = getNormalisedStep();
            const auto norm_pos = getNormalisedValue();
            const auto hi = range.convertFrom0to1(std::min(1.0, norm_pos + norm_step));
            const auto lo = range.convertFrom0to1(std::max(0.0, norm_pos - norm_step));
            const auto local_step = (norm_pos > 0.0 && norm_pos < 1.0)
                ? (hi - lo) * 0.5
                : (hi - lo);
            return std::clamp(std::max(min_step, local_step), min_step, span);
        }

        /**
         * @return the current value as text, using the slider's default conversion if no formatter is set
         */
        juce::String getFormattedValue() {
            if (value_formatter_) {
                return value_formatter_(getValue());
            }
            return getTextFromValue(getValue());
        }

        /**
         * apply a text edit only while the slider is visible and enabled
         * @param text the proposed value with an optional unit suffix
         * @return true if the input was accepted, even if the value stayed the same
         */
        bool applyValidatedString(const juce::String& text) {
            if (!isEnabled() || !isShowing()) {
                return false;
            }
            if (const auto parsed = parseValidatedNumber(text, unit_kind_, custom_string_parser_)) {
                setValueWithGesture(*parsed);
                return true;
            }
            return false;
        }

        /**
         * select the formatted value for editing and transfer keyboard focus to the editor
         */
        void openTextEditor() {
            if (!isEnabled() || !isShowing() || editor_ != nullptr) {
                return;
            }
            initial_editor_text_ = getFormattedValue();
            editor_ = std::make_unique<juce::TextEditor>();
            editor_->setTitle(getTitle());
            editor_->setMultiLine(false);
            editor_->setReturnKeyStartsNewLine(false);
            editor_->setText(initial_editor_text_, false);
            editor_->selectAll();
            editor_->addListener(this);
            editor_->addKeyListener(&editor_key_interceptor_);
            attachAncestorWatchers();
            if (overlay_host_ != nullptr) {
                overlay_host_->mountEditor(*editor_);
            } else {
                addAndMakeVisible(*editor_);
                editor_->setBounds(getLocalBounds());
            }
            editor_->grabKeyboardFocus();
        }

        void resized() override {
            juce::Slider::resized();
            if (editor_ != nullptr && overlay_host_ == nullptr) {
                editor_->setBounds(getLocalBounds());
            }
        }

        void visibilityChanged() override {
            juce::Slider::visibilityChanged();
            if (!isShowing()) {
                closeTextEditor(false, false, true);
            }
        }

        void parentHierarchyChanged() override {
            juce::Slider::parentHierarchyChanged();
            if (!isShowing()) {
                closeTextEditor(false, false, true);
            }
        }

        void enablementChanged() override {
            juce::Slider::enablementChanged();
            if (!isEnabled()) {
                closeTextEditor(false, false, true);
            }
        }

        /**
         * handle slider adjustments, reset and text entry while leaving host shortcuts available
         * @param key the key press delivered to the slider
         * @return true if the slider handled the key
         */
        bool keyPressed(const juce::KeyPress& key) override {
            if (!isEnabled()) {
                return false;
            }
            const auto mods = key.getModifiers();
            if (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown()) {
                return false;
            }

            const auto code = key.getKeyCode();
            const auto step = getNormalisedStep();
            const auto delta = mods.isShiftDown() ? step * 0.1 : step;

            if (code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey) {
                setNormalisedValueWithGesture(getNormalisedValue() + delta, 1.0);
                return true;
            }
            if (code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey) {
                setNormalisedValueWithGesture(getNormalisedValue() - delta, -1.0);
                return true;
            }
            if (code == juce::KeyPress::pageUpKey) {
                setNormalisedValueWithGesture(getNormalisedValue() + std::max(step, 0.1), 1.0);
                return true;
            }
            if (code == juce::KeyPress::pageDownKey) {
                setNormalisedValueWithGesture(getNormalisedValue() - std::max(step, 0.1), -1.0);
                return true;
            }
            if (code == juce::KeyPress::homeKey) {
                setNormalisedValueWithGesture(0.0, 0.0);
                return true;
            }
            if (code == juce::KeyPress::endKey) {
                setNormalisedValueWithGesture(1.0, 0.0);
                return true;
            }
            if (code == juce::KeyPress::returnKey && !mods.isShiftDown()) {
                openTextEditor();
                return true;
            }
            if (code == juce::KeyPress::backspaceKey || code == juce::KeyPress::deleteKey) {
                if (isDoubleClickReturnEnabled()) {
                    setValueWithGesture(getDoubleClickReturnValue());
                }
                return true;
            }
            return false;
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
            return std::make_unique<Handler>(*this);
        }

    private:
        class Handler final : public juce::AccessibilityHandler {
        public:
            explicit Handler(AccessibleSlider& owner) :
                juce::AccessibilityHandler(
                    owner,
                    juce::AccessibilityRole::slider,
                    juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [&owner]() {
                        owner.openTextEditor();
                    }),
                    Interfaces{std::make_unique<ValueInterface>(owner)}),
                owner_(owner) {
            }

            juce::String getHelp() const override {
                const auto help = owner_.getHelpText();
                return help.isNotEmpty() ? help : owner_.getTooltip();
            }

        private:
            /**
             * route numeric and text edits from accessibility clients through the slider's gesture handling
             */
            class ValueInterface final : public juce::AccessibilityValueInterface {
            public:
                explicit ValueInterface(AccessibleSlider& owner) :
                    owner_(owner) {
                }

                bool isReadOnly() const override { return !owner_.isEnabled(); }

                double getCurrentValue() const override { return owner_.getValue(); }

                juce::String getCurrentValueAsString() const override { return owner_.getFormattedValue(); }

                void setValue(const double new_value) override {
                    if (isReadOnly() || !owner_.isShowing()) {
                        return;
                    }
                    owner_.setValueWithGesture(new_value);
                }

                void setValueAsString(const juce::String& new_value) override {
                    if (isReadOnly() || !owner_.isShowing()) {
                        return;
                    }
                    if (!owner_.applyValidatedString(new_value)) {
                        owner_.reportInvalidInput();
                    }
                }

                AccessibleValueRange getRange() const override {
                    const auto& range = owner_.getNormalisableRange();
                    return {{range.start, range.end}, owner_.getAccessibilityStep()};
                }

            private:
                AccessibleSlider& owner_;
            };

            AccessibleSlider& owner_;
        };

        /**
         * commit the edit before moving focus with Tab or Shift+Tab
         */
        class EditorKeyInterceptor final : public juce::KeyListener {
        public:
            explicit EditorKeyInterceptor(AccessibleSlider& owner) :
                owner_(owner) {
            }

            bool keyPressed(const juce::KeyPress& key, juce::Component*) override {
                if (key.isKeyCode(juce::KeyPress::tabKey)
                    && !key.getModifiers().isCommandDown()
                    && !key.getModifiers().isCtrlDown()
                    && !key.getModifiers().isAltDown()) {
                    owner_.handleEditorTabKey(!key.getModifiers().isShiftDown());
                    return true;
                }
                return false;
            }

        private:
            AccessibleSlider& owner_;
        };

        void attachAncestorWatchers() {
            detachAncestorWatchers();
            // the overlay can stay visible when a slider group is hidden
            for (auto* comp = getParentComponent(); comp != nullptr; comp = comp->getParentComponent()) {
                comp->addComponentListener(this);
                watched_ancestors_.emplace_back(comp);
            }
        }

        void detachAncestorWatchers() {
            for (auto& comp : watched_ancestors_) {
                if (comp != nullptr) {
                    comp->removeComponentListener(this);
                }
            }
            watched_ancestors_.clear();
        }

        void reportInvalidInput() {
            const auto msg = "Invalid value for " + getTitle() + ". Value remains " + getFormattedValue();
            announce(*this, msg, juce::AccessibilityHandler::AnnouncementPriority::high);
            if (overlay_host_ != nullptr) {
                overlay_host_->showStatusMessage(msg);
            }
        }

        void focusAccessibleFallback() {
            for (auto* ancestor = getParentComponent(); ancestor != nullptr; ancestor = ancestor->
                 getParentComponent()) {
                if (!ancestor->isShowing() || !ancestor->isEnabled()) {
                    continue;
                }
                if (auto traverser = ancestor->createKeyboardFocusTraverser()) {
                    const auto candidates = traverser->getAllComponents(ancestor);
                    for (auto* candidate : candidates) {
                        if (candidate != nullptr && candidate != this
                            && candidate->isShowing() && candidate->isEnabled()
                            && candidate->isAccessible()) {
                            candidate->grabKeyboardFocus();
                            return;
                        }
                    }
                }
            }
        }

        void handleEditorTabKey(const bool move_to_next) {
            // announce invalid input after moving focus
            const bool rejected = closeTextEditor(true, false, false, false);
            if (isShowing() && isEnabled()) {
                moveKeyboardFocusToSibling(move_to_next);
            }
            if (rejected) {
                reportInvalidInput();
            }
        }

        /**
         * detach the editor before applying an edit or moving focus
         * @param commit try to apply changed text while the slider is visible and enabled
         * @param restore_focus return focus to the slider if available
         * @param allow_fallback_focus try another control if the editor had focus and the slider cannot take it
         * @param report_rejection true to report invalid input here, false to defer reporting to the caller
         * @return true only if the submitted text was rejected
         */
        bool closeTextEditor(const bool commit,
                             const bool restore_focus,
                             const bool allow_fallback_focus = false,
                             const bool report_rejection = true) {
            if (editor_ == nullptr) {
                return false;
            }
            const bool editor_had_focus = editor_->hasKeyboardFocus(true);
            const auto text = editor_->getText();
            // avoid rounding the value when the displayed text is unchanged
            const auto unchanged = (text.trim() == initial_editor_text_.trim());
            auto old_editor = std::move(editor_);
            old_editor->removeListener(this);
            old_editor->removeKeyListener(&editor_key_interceptor_);
            detachAncestorWatchers();
            // prevent automatic focus transfer when removing the editor
            old_editor->giveAwayKeyboardFocus();
            if (overlay_host_ != nullptr) {
                overlay_host_->unmountEditor(*old_editor);
            } else {
                removeChildComponent(old_editor.get());
            }
            bool rejected = false;
            if (commit && !unchanged && isShowing() && isEnabled()) {
                rejected = !applyValidatedString(text);
            }
            if (restore_focus && isShowing() && isEnabled()) {
                grabKeyboardFocus();
            } else if (allow_fallback_focus && editor_had_focus) {
                focusAccessibleFallback();
            }
            if (rejected && report_rejection) {
                reportInvalidInput();
            }
            return rejected;
        }

        void componentVisibilityChanged(juce::Component&) override {
            if (!isShowing()) {
                closeTextEditor(false, false, true);
            }
        }

        void componentEnablementChanged(juce::Component&) override {
            if (!isEnabled()) {
                closeTextEditor(false, false, true);
            }
        }

        void componentParentHierarchyChanged(juce::Component&) override {
            if (!isShowing()) {
                closeTextEditor(false, false, true);
            }
        }

        void textEditorReturnKeyPressed(juce::TextEditor&) override {
            closeTextEditor(true, true);
        }

        void textEditorEscapeKeyPressed(juce::TextEditor&) override {
            closeTextEditor(false, true);
        }

        void textEditorFocusLost(juce::TextEditor&) override {
            closeTextEditor(true, false);
        }

        UnitKind unit_kind_{UnitKind::kUnitless};
        AccessibleOverlayHost* overlay_host_{nullptr};
        std::function<juce::String(double)> value_formatter_;
        std::function<std::optional<double>(const std::string&)> custom_string_parser_;
        std::function<void()> on_user_edit_;
        juce::String initial_editor_text_;
        std::unique_ptr<juce::TextEditor> editor_;
        EditorKeyInterceptor editor_key_interceptor_;
        std::vector<juce::Component::SafePointer<juce::Component>> watched_ancestors_;
    };
}
