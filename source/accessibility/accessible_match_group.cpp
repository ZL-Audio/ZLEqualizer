// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY

#include "accessible_match_group.hpp"

#include <utility>

#include "../panel/control_panel/match_control_panel.hpp"
#include "accessible_value.hpp"

namespace zlaccessibility {
    namespace {
        using Target = zlpanel::MatchFFTPanel::SideMode;

        constexpr int targetID(const Target mode) {
            return static_cast<int>(mode) + 1;
        }

        bool canRestoreFocus(const juce::Component& button) {
            if (!button.isShowing() || !button.isEnabled() || button.isCurrentlyBlockedByAnotherModalComponent()) {
                return false;
            }
            // leave focus alone if the user switched windows or applications
            const auto* peer = button.getPeer();
            const auto* focused = juce::Component::getCurrentlyFocusedComponent();
            return peer != nullptr && (focused == nullptr || focused->getPeer() == peer)
                && (peer->isFocused() || juce::Process::isForegroundProcess());
        }
    }

    AccessibleMatchGroup::AccessibleMatchGroup(zlpanel::MatchControlPanel& panel, AccessibleOverlayHost& overlay_host,
                                               std::function<void()> on_close) :
        AccessibleGroup("EQ Match"), panel_(panel) {
        // keep file dialogs out of arrow key navigation
        setupComboBox(target_box_, "Target", {}, *this);
        target_box_.addItem("Sidechain", targetID(Target::kSide));
        target_box_.addItem("Flat", targetID(Target::kFlat));
        target_box_.addItem("Balanced", targetID(Target::kBalance));
        target_box_.addItem("Natural", targetID(Target::kNatural));
        target_box_.addItem("Preset", targetID(Target::kPreset));
        target_box_.onChange = [this]() {
            const auto id = target_box_.getSelectedId();
            if (id > 0 && id != targetID(Target::kPreset)) {
                panel_.setTargetMode(static_cast<Target>(id - 1));
                syncFromState();
            }
        };

        setupActionButton(load_button_, "Load Target Preset", *this);
        load_button_.onClick = [this]() { panel_.loadFromPreset(makePresetCallback(load_button_)); };

        const auto bind_slider = [this, &overlay_host](AccessibleSlider& slider, juce::Slider& source) {
            slider.setOverlayHost(&overlay_host);
            slider.setNormalisableRange(source.getNormalisableRange());
            slider.setDoubleClickReturnValue(source.isDoubleClickReturnEnabled(), source.getDoubleClickReturnValue());
            slider.setOnUserEdit([&slider, &source]() {
                source.setValue(slider.getValue(), juce::sendNotificationSync);
            });
            addAndMakeVisible(slider);
        };
        bind_slider(shift_slider_, panel_.getShiftSlider());
        shift_slider_.setValueFormatter(formatSignedDecibels);
        bind_slider(scale_slider_, panel_.getScaleSlider());
        scale_slider_.setValueFormatter([](const double value) { return formatPercent(value * 100.0); });
        bind_slider(tilt_slider_, panel_.getTiltSlider());
        tilt_slider_.setValueFormatter([](const double value) { return formatSignedDecibels(value) + "/oct"; });

        setupComboBox(limit_box_, "Gain Limit", {"6 dB", "12 dB", "30 dB", "Unlimited"}, *this);
        limit_box_.onChange = [this]() {
            panel_.getLimitBox().setSelectedItemIndex(limit_box_.getSelectedItemIndex(), juce::sendNotificationSync);
            last_limit_index_ = panel_.getLimitBox().getSelectedItemIndex();
        };

        setupActionButton(fit_button_, "Fit, replaces all EQ bands", *this);
        fit_button_.onClick = [this]() {
            if (panel_.isTargetUpdating()) {
                announce(*this, "Updating target");
            } else if (panel_.startFit()) {
                syncFromState();
            } else {
                announce(*this, getStatus());
            }
        };

        num_band_slider_.setOverlayHost(&overlay_host);
        num_band_slider_.setOnUserEdit([this]() {
            // a reset can discard the fit before the next refresh
            if (auto* source = panel_.getNumBandSlider()) {
                source->setValue(num_band_slider_.getValue(), juce::sendNotificationSync);
            }
        });
        addChildComponent(num_band_slider_);

        setupActionButton(save_button_, "Save Target Preset", *this);
        save_button_.onClick = [this]() { panel_.saveToPreset(makePresetCallback(save_button_)); };

        setupActionButton(reset_button_, "Reset EQ Match", *this);
        reset_button_.setTooltip("Clear fitted bands and restart analysis");
        reset_button_.onClick = [this]() {
            const auto previous_title = getTitle();
            panel_.resetMatch();
            syncFromState();
            if (getTitle() == previous_title) {
                announce(*this, "Analysis restarted");
            }
        };

        setupActionButton(close_button_, "Close EQ Match", *this);
        close_button_.setTooltip("Keep the current EQ bands and return to band editing");
        close_button_.onClick = std::move(on_close);
    }

    std::function<void(const juce::String&)> AccessibleMatchGroup::makePresetCallback(juce::TextButton& button) {
        const juce::Component::SafePointer<AccessibleMatchGroup> group(this);
        const juce::Component::SafePointer<juce::TextButton> source(&button);
        return [group, source](const juce::String& message) {
            if (group == nullptr || !group->isShowing()) {
                return;
            }
            group->syncFromState(SyncReason::kPreset);

            // let the native chooser release focus before announcing the result
            juce::MessageManager::callAsync([group, source, message]() {
                if (group == nullptr || !group->panel_.isVisible() || source == nullptr || !canRestoreFocus(*source)) {
                    return;
                }
                source->grabKeyboardFocus();
                if (source != nullptr) {
                    announce(*source, message);
                }
            });
        };
    }

    void AccessibleMatchGroup::syncFromState(const SyncReason reason, const bool toggle_focused) {
        const auto target_id = targetID(panel_.getTargetMode());
        // keep open and preset feedback pending until the analyzer catches up
        if (reason != SyncReason::kRefresh || target_id != last_target_id_) {
            pending_status_reason_ = reason;
        }

        // preserve pending keyboard selections until the combo box delivers onChange
        if (target_id != last_target_id_) {
            last_target_id_ = target_id;
            target_box_.setItemEnabled(targetID(Target::kPreset), target_id == targetID(Target::kPreset));
            target_box_.setSelectedId(target_id, juce::dontSendNotification);
        }
        const auto limit_index = panel_.getLimitBox().getSelectedItemIndex();
        if (limit_index != last_limit_index_) {
            last_limit_index_ = limit_index;
            limit_box_.setSelectedItemIndex(limit_index, juce::dontSendNotification);
        }
        shift_slider_.setValue(panel_.getShiftSlider().getValue(), juce::dontSendNotification);
        scale_slider_.setValue(panel_.getScaleSlider().getValue(), juce::dontSendNotification);
        tilt_slider_.setValue(panel_.getTiltSlider().getValue(), juce::dontSendNotification);
        syncBandCount();

        if (panel_.isTargetUpdating()) {
            setTitle("EQ Match");
            return;
        }
        const auto status_reason = std::exchange(pending_status_reason_, SyncReason::kRefresh);
        const auto status = getStatus();
        const auto title = "EQ Match, " + status;
        const auto changed = getTitle() != title;
        if (changed) {
            setTitle(title);
            if (auto* handler = getAccessibilityHandler()) {
                handler->notifyAccessibilityEvent(juce::AccessibilityEvent::titleChanged);
            }
        }
        if (status_reason != SyncReason::kPreset && (changed || status_reason == SyncReason::kOpen)
            && (toggle_focused || hasKeyboardFocus(true))) {
            // the analyzer can finish another target before the next accessibility refresh
            const juce::Component::SafePointer<AccessibleMatchGroup> group(this);
            const auto is_current = [group, title, status]() {
                return group != nullptr && group->isShowing() && group->getTitle() == title
                    && !group->panel_.isTargetUpdating() && group->getStatus() == status;
            };
            announce(*this, status, juce::AccessibilityHandler::AnnouncementPriority::medium, is_current);
        }
    }

    void AccessibleMatchGroup::syncBandCount() {
        auto* source = panel_.getNumBandSlider();
        if (source != nullptr) {
            if (!num_band_slider_.isVisible()
                || !juce::approximatelyEqual(source->getMaximum(), num_band_slider_.getMaximum())) {
                num_band_slider_.setNormalisableRange(source->getNormalisableRange());
            }
            num_band_slider_.setDoubleClickReturnValue(true, source->getDoubleClickReturnValue());
            num_band_slider_.setValue(source->getValue(), juce::dontSendNotification);
        }
        const auto available = source != nullptr;
        if (num_band_slider_.isVisible() != available) {
            if (!available && num_band_slider_.hasKeyboardFocus(true)) {
                fit_button_.grabKeyboardFocus();
            }
            num_band_slider_.setVisible(available);
            if (auto* handler = getAccessibilityHandler()) {
                handler->notifyAccessibilityEvent(juce::AccessibilityEvent::structureChanged);
            }
        }
    }

    juce::String AccessibleMatchGroup::getStatus() const {
        if (panel_.isFitting()) {
            return "Fitting EQ bands";
        }
        if (!panel_.isDiffReady()) {
            return panel_.getTargetMode() == Target::kSide
                ? "Play at least four seconds of audio with a sidechain signal"
                : "Play at least four seconds of audio to enable fitting";
        }
        if (panel_.hasFit()) {
            if (!num_band_slider_.isVisible()) {
                return "Fit complete, no bands available";
            }
            const auto suggested = juce::roundToInt(num_band_slider_.getDoubleClickReturnValue());
            const auto maximum = juce::roundToInt(num_band_slider_.getMaximum());
            return "Fit complete, suggested " + juce::String(suggested) + " of " + juce::String(maximum)
                + (maximum == 1 ? " band" : " bands");
        }
        return "Ready to fit";
    }
}

#endif
