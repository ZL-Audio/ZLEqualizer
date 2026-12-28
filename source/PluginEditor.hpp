// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "state/ui_state.hpp"

#include "PluginProcessor.hpp"

#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY
#include "accessibility/accessible_layer.hpp"
#include "accessibility/accessible_overlay_host.hpp"
#endif
#include "panel/main_panel.hpp"
#include "state/state.hpp"

//==============================================================================
class PluginEditor final : public juce::AudioProcessorEditor,
                           private juce::MultiTimer,
                           private juce::ValueTree::Listener,
                           private juce::AsyncUpdater
#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY
                           , private juce::KeyListener
#endif
{
public:
    explicit PluginEditor(PluginProcessor& p);

    ~PluginEditor() override;

    //==============================================================================
    void paint(juce::Graphics&) override;

    void resized() override;

    void visibilityChanged() override;

    void parentHierarchyChanged() override;

    void minimisationStateChanged(bool isNowMinimised) override;

#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY
    /**
     * route Tab and Shift+Tab from the editor into the accessible controls
     * @param key the key press received by the editor
     * @return true if a control requested focus
     */
    bool keyPressed(const juce::KeyPress& key) override;

    /**
     * @return the root handler for a window or focus container, otherwise an ignored wrapper
     * @note a host wrapper already exposes the control layer and active text editor
     */
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
#endif

    int getControlParameterIndex(Component& c) override;

    void mouseDown(const juce::MouseEvent& event) override;

private:
    PluginProcessor& p_ref_;
    zlstate::DummyProcessor dummy_processor_;
    juce::AudioProcessorValueTreeState state_;
    zlstate::Property property_;
    juce::Value last_ui_width_, last_ui_height_;

    zlgui::UIState base_;
    zlpanel::MainPanel main_panel_;
#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY
    zlaccessibility::AccessibleOverlayHost accessible_overlay_host_;
    zlaccessibility::AccessibleLayer accessible_layer_;
#endif

    std::unique_ptr<juce::VBlankAttachment> vblank_;
#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY
    juce::Component::SafePointer<juce::Component> host_focus_wrapper_;
#endif

    static constexpr int kVisibilityTimer = 0;
    static constexpr int kPropertySaveTimer = 1;
#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY
    static constexpr int kAccessibilitySyncTimer = 2;
#endif

    static constexpr int kPropertySaveDelayMS = 1000;
#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY
    static constexpr int kAccessibilitySyncIntervalMS = 100;
#endif

    void timerCallback(int timer_id) override;

    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property) override;

    void handleAsyncUpdate() override;

#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY
    /**
     * route entry keys received by the host wrapper through the editor's focus rules
     * @param key the key press received by the wrapper
     * @param originating_component the original key event target
     * @return true if a control requested focus
     */
    bool keyPressed(const juce::KeyPress& key, juce::Component* originating_component) override;

    /**
     * leave traversal within the accessibility layer to its controls
     * @param key the key press from the editor or host wrapper
     * @return true if Tab or Shift+Tab requested focus at the corresponding boundary
     */
    bool handleEntryTabKey(const juce::KeyPress& key);

    /**
     * move the entry key listener to the current top-level host component after reparenting
     */
    void updateHostFocusWrapper();
#endif

    void updateIsShowing();

    void schedulePropertySave();

    void flushPendingPropertySave();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};
