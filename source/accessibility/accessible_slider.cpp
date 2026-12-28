// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY

#include "accessible_slider.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "accessible_overlay_host.hpp"
#include "accessible_widgets.hpp"

namespace zlaccessibility {
    class AccessibleSlider::Handler final : public juce::AccessibilityHandler {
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

    AccessibleSlider::EditorKeyInterceptor::EditorKeyInterceptor(AccessibleSlider& owner) :
        owner_(owner) {
    }

    bool AccessibleSlider::EditorKeyInterceptor::keyPressed(const juce::KeyPress& key, juce::Component*) {
        if (key.isKeyCode(juce::KeyPress::tabKey)
            && !key.getModifiers().isCommandDown()
            && !key.getModifiers().isCtrlDown()
            && !key.getModifiers().isAltDown()) {
            owner_.handleEditorTabKey(!key.getModifiers().isShiftDown());
            return true;
        }
        return false;
    }

    AccessibleSlider::AccessibleSlider(const juce::String& title, const zlpanel::value_format::ValueFormat& format,
                                       const UnitKind unit_kind) :
        format_(format), unit_kind_(unit_kind),
        editor_key_interceptor_(*this) {
        setSliderStyle(juce::Slider::LinearHorizontal);
        setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        setScrollWheelEnabled(false);
        setDoubleClickReturnValue(true, 0.0);
        setWantsKeyboardFocus(true);
        setTitle(title);
    }

    AccessibleSlider::~AccessibleSlider() {
        closeTextEditor(false, false);
    }

    void AccessibleSlider::setOverlayHost(AccessibleOverlayHost* host) {
        overlay_host_ = host;
    }

    void AccessibleSlider::setCustomStringParser(std::function<std::optional<double>(const std::string&)> parser) {
        custom_string_parser_ = std::move(parser);
    }

    void AccessibleSlider::setOnUserEdit(std::function<void()> callback) {
        on_user_edit_ = std::move(callback);
    }

    void AccessibleSlider::setValueWithGesture(const double value) {
        if (!std::isfinite(value)) {
            return;
        }
        const auto new_value = getNormalisableRange().snapToLegalValue(value);
        if (!juce::approximatelyEqual(new_value, getValue())) {
            juce::Slider::ScopedDragNotification drag_notification{*this};
            setValue(new_value, juce::sendNotificationSync);
            if (on_user_edit_) {
                on_user_edit_();
            }
        }
    }

    double AccessibleSlider::getNormalisedValue() const {
        const auto& range = getNormalisableRange();
        if (range.end <= range.start) {
            return 0.0;
        }
        return std::clamp(range.convertTo0to1(getValue()), 0.0, 1.0);
    }

    double AccessibleSlider::getNormalisedStep() const {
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

    void AccessibleSlider::setNormalisedValueWithGesture(const double target_proportion, const double direction_hint) {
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

    double AccessibleSlider::getAccessibilityStep() const {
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

    juce::String AccessibleSlider::getFormattedValue() const {
        return formatValue(getValue());
    }

    juce::String AccessibleSlider::formatValue(const double value) const {
        return formatCompactValue(format_, unit_kind_, value);
    }

    bool AccessibleSlider::applyValidatedString(const juce::String& text) {
        if (!isEnabled() || !isShowing()) {
            return false;
        }
        if (const auto parsed = parseValidatedNumber(text, unit_kind_, custom_string_parser_)) {
            setValueWithGesture(*parsed);
            return true;
        }
        return false;
    }

    void AccessibleSlider::openTextEditor() {
        if (!isEnabled() || !isShowing() || editor_ != nullptr) {
            return;
        }
        initial_editor_text_ = getFormattedValue();
        editor_ = std::make_unique<juce::TextEditor>();
        // hide the unnamed viewport while keeping the editable field accessible
        for (auto* child : editor_->getChildren()) {
            child->setAccessible(false);
        }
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

    void AccessibleSlider::resized() {
        juce::Slider::resized();
        if (editor_ != nullptr && overlay_host_ == nullptr) {
            editor_->setBounds(getLocalBounds());
        }
    }

    void AccessibleSlider::visibilityChanged() {
        juce::Slider::visibilityChanged();
        if (!isShowing()) {
            closeTextEditor(false, false, true);
        }
    }

    void AccessibleSlider::parentHierarchyChanged() {
        juce::Slider::parentHierarchyChanged();
        if (!isShowing()) {
            closeTextEditor(false, false, true);
        }
    }

    void AccessibleSlider::enablementChanged() {
        juce::Slider::enablementChanged();
        if (!isEnabled()) {
            closeTextEditor(false, false, true);
        }
    }

    bool AccessibleSlider::keyPressed(const juce::KeyPress& key) {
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

    std::unique_ptr<juce::AccessibilityHandler> AccessibleSlider::createAccessibilityHandler() {
        return std::make_unique<Handler>(*this);
    }

    void AccessibleSlider::attachAncestorWatchers() {
        detachAncestorWatchers();
        for (auto* comp = getParentComponent(); comp != nullptr; comp = comp->getParentComponent()) {
            comp->addComponentListener(this);
            watched_ancestors_.emplace_back(comp);
        }
    }

    void AccessibleSlider::detachAncestorWatchers() {
        for (auto& comp : watched_ancestors_) {
            if (comp != nullptr) {
                comp->removeComponentListener(this);
            }
        }
        watched_ancestors_.clear();
    }

    void AccessibleSlider::reportInvalidInput() {
        const auto msg = "Invalid value for " + getTitle() + ". Value remains " + getFormattedValue();
        announce(*this, msg, juce::AccessibilityHandler::AnnouncementPriority::high);
        if (overlay_host_ != nullptr) {
            overlay_host_->showStatusMessage(msg);
        }
    }

    void AccessibleSlider::focusAccessibleFallback() {
        for (auto* ancestor = getParentComponent(); ancestor != nullptr; ancestor = ancestor->getParentComponent()) {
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

    void AccessibleSlider::handleEditorTabKey(const bool move_to_next) {
        const bool rejected = closeTextEditor(true, false, false, false);
        if (isShowing() && isEnabled()) {
            moveKeyboardFocusToSibling(move_to_next);
        }
        if (rejected) {
            reportInvalidInput();
        }
    }

    bool AccessibleSlider::closeTextEditor(const bool commit,
                                           const bool restore_focus,
                                           const bool allow_fallback_focus,
                                           const bool report_rejection) {
        if (editor_ == nullptr) {
            return false;
        }
        const bool editor_had_focus = editor_->hasKeyboardFocus(true);
        const auto text = editor_->getText();
        // preserve full precision when the displayed text is unchanged
        const auto unchanged = (text.trim() == initial_editor_text_.trim());
        auto old_editor = std::move(editor_);
        old_editor->removeListener(this);
        old_editor->removeKeyListener(&editor_key_interceptor_);
        detachAncestorWatchers();
        // prevent automatic focus transfer on removal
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

    void AccessibleSlider::componentVisibilityChanged(juce::Component&) {
        if (!isShowing()) {
            closeTextEditor(false, false, true);
        }
    }

    void AccessibleSlider::componentEnablementChanged(juce::Component&) {
        if (!isEnabled()) {
            closeTextEditor(false, false, true);
        }
    }

    void AccessibleSlider::componentParentHierarchyChanged(juce::Component&) {
        if (!isShowing()) {
            closeTextEditor(false, false, true);
        }
    }

    void AccessibleSlider::textEditorReturnKeyPressed(juce::TextEditor&) {
        closeTextEditor(true, true);
    }

    void AccessibleSlider::textEditorEscapeKeyPressed(juce::TextEditor&) {
        closeTextEditor(false, true);
    }

    void AccessibleSlider::textEditorFocusLost(juce::TextEditor&) {
        closeTextEditor(true, false);
    }
}

#endif
