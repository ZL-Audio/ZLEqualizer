// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY

#include "accessible_layer.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "../panel/helper/band_helper.hpp"
#include "../panel/helper/freq_helper.hpp"

namespace zlaccessibility {
    namespace {
        void setupToggle(juce::ToggleButton& button, const juce::String& title, juce::Component& parent) {
            button.setButtonText(title);
            button.setTitle(title);
            button.setToggleable(true);
            button.setClickingTogglesState(true);
            button.setWantsKeyboardFocus(true);
            parent.addAndMakeVisible(button);
        }

        void setupActionButton(juce::TextButton& button, const juce::String& title, juce::Component& parent) {
            button.setButtonText(title);
            button.setTitle(title);
            button.setWantsKeyboardFocus(true);
            parent.addAndMakeVisible(button);
        }

        void setupComboBox(juce::ComboBox& box,
                           const juce::String& title,
                           const juce::StringArray& choices,
                           juce::Component& parent) {
            box.setTitle(title);
            box.addItemList(choices, 1);
            box.setScrollWheelEnabled(false);
            box.setWantsKeyboardFocus(true);
            parent.addAndMakeVisible(box);
        }

        void layoutChildrenInGroup(juce::Component& group) {
            const auto bounds = group.getLocalBounds();
            if (bounds.isEmpty()) {
                return;
            }
            for (int i = 0; i < group.getNumChildComponents(); ++i) {
                if (auto* child = group.getChildComponent(i)) {
                    child->setBounds(bounds);
                }
            }
        }

#if JUCE_WINDOWS
        bool hasEditorFocus(const AccessibleLayer& layer) {
            // The text overlay is a sibling of the layer in the same editor.
            const auto* editor = layer.getParentComponent();
            return layer.isShowing() && editor != nullptr && editor->hasKeyboardFocus(true);
        }
#endif
    }

    void announce(juce::Component& source, const juce::String& message,
                  const juce::AccessibilityHandler::AnnouncementPriority priority) {
        // A band or its text editor can disappear before the notification is delivered.
        auto* layer = dynamic_cast<AccessibleLayer*>(&source);
        if (layer == nullptr) {
            layer = source.findParentComponentOfClass<AccessibleLayer>();
        }
        if (layer == nullptr) {
            return;
        }

        const auto deliver = [message, priority](AccessibleLayer& target) {
            if (auto* handler = target.getAccessibilityHandler()) {
                handler->announce(message, priority);
            }
        };
#if JUCE_WINDOWS
        // Let UIA process focus changes first, then recheck that the editor is still active.
        if (hasEditorFocus(*layer)) {
            juce::MessageManager::callAsync([safe = juce::Component::SafePointer<AccessibleLayer>(layer), deliver]() {
                if (safe != nullptr && hasEditorFocus(*safe)) {
                    deliver(*safe);
                }
            });
        }
#else
        deliver(*layer);
#endif
    }

    AccessibleLayer::AccessibleLayer(PluginProcessor& p, zlgui::UIState& base, AccessibleOverlayHost& overlay_host)
        : p_ref_(p),
          base_(base),
          overlay_host_(overlay_host),
          output_gain_slider_("Output Gain", UnitKind::kDecibels),
          gain_scale_slider_("Gain Scale", UnitKind::kPercent),
          lookahead_slider_("Lookahead", UnitKind::kMilliseconds),
          collision_strength_slider_("Collision Strength", UnitKind::kNormalizedPercent),
          filter_structure_attach_(filter_structure_box_, p.parameters_, zlp::PFilterStructure::kID, updater_),
          bypass_attach_(bypass_button_, p.parameters_, zlp::PBypass::kID, updater_),
          ext_side_attach_(ext_side_button_, p.parameters_, zlp::PExtSide::kID, updater_,
                           juce::dontSendNotification),
          output_gain_attach_(output_gain_slider_, p.parameters_, zlp::POutputGain::kID, updater_),
          gain_scale_attach_(gain_scale_slider_, p.parameters_, zlp::PGainScale::kID, updater_),
          static_gain_attach_(static_gain_button_, p.parameters_, zlp::PStaticGain::kID, updater_),
          auto_gain_attach_(auto_gain_button_, p.parameters_, zlp::PAutoGain::kID, updater_),
          phase_flip_attach_(phase_flip_button_, p.parameters_, zlp::PPhaseFlip::kID, updater_),
          output_stereo_attach_(output_stereo_box_, p.parameters_, zlp::POutputStereo::kID, updater_),
          lookahead_attach_(lookahead_slider_, p.parameters_, zlp::PLookahead::kID, updater_),
          fft_pre_attach_(fft_pre_button_, p.parameters_NA_, zlstate::PFFTPreON::kID, updater_),
          fft_post_attach_(fft_post_button_, p.parameters_NA_, zlstate::PFFTPostON::kID, updater_),
          fft_side_attach_(fft_side_button_, p.parameters_NA_, zlstate::PFFTSideON::kID, updater_),
          fft_speed_attach_(fft_speed_box_, p.parameters_NA_, zlstate::PFFTSpeed::kID, updater_),
          fft_slope_attach_(fft_slope_box_, p.parameters_NA_, zlstate::PFFTTilt::kID, updater_),
          fft_smooth_type_attach_(fft_smooth_type_box_, p.parameters_NA_, zlstate::PFFTSmoothType::kID, updater_),
          fft_smooth_oct_attach_(fft_smooth_oct_box_, p.parameters_NA_, zlstate::PFFTSmoothOCTValue::kID, updater_),
          fft_smooth_erb_attach_(fft_smooth_erb_box_, p.parameters_NA_, zlstate::PFFTSmoothERBValue::kID, updater_),
          fft_freeze_attach_(fft_freeze_button_, p.parameters_NA_, zlstate::PFFTFreezeON::kID, updater_),
          fft_stereo_attach_(fft_stereo_box_, p.parameters_NA_, zlstate::PFFTStereo::kID, updater_),
          collision_attach_(collision_button_, p.parameters_NA_, zlstate::PCollisionON::kID, updater_),
          collision_strength_attach_(collision_strength_slider_, p.parameters_NA_, zlstate::PCollisionStrength::kID,
                                     updater_),
          value_display_attach_(value_display_button_, p.parameters_NA_, zlstate::PValueDisplayON::kID, updater_),
          meter_display_attach_(meter_display_button_, p.parameters_NA_, zlstate::PMeterDisplayON::kID, updater_),
          piano_roll_attach_(piano_roll_button_, p.parameters_NA_, zlstate::PPianoRollON::kID, updater_),
          eq_max_db_attach_(eq_max_db_box_, p.parameters_NA_, zlstate::PEQMaxDB::kID, updater_) {
        setLookAndFeel(&no_paint_laf_);
        setInterceptsMouseClicks(false, false);
        setFocusContainerType(FocusContainerType::focusContainer);
        setTitle("ZL Equalizer");

        // Global Controls
        setupComboBox(filter_structure_box_, "Filter Structure", zlp::PFilterStructure::kChoices, global_group_);
        setupToggle(bypass_button_, "Plugin Bypass", global_group_);
        setupToggle(ext_side_button_, "External Sidechain", global_group_);
        ext_side_button_.onClick = [this]() {
            if (syncing_) {
                return;
            }
            if (ext_side_button_.getToggleState()) {
                auto* para = p_ref_.parameters_NA_.getParameter(zlstate::PFFTSideON::kID);
                zlpanel::updateValue(para, 1.f);
            }
        };
        setupToggle(ui_settings_button_, "UI Settings", global_group_);
        ui_settings_button_.onClick = [this]() {
            if (syncing_) {
                return;
            }
            base_.setPanelProperty(zlgui::PanelSettingIdx::kUISettingPanel,
                                   ui_settings_button_.getToggleState() ? 1.f : 0.f);
        };
        addAndMakeVisible(global_group_);

        // EQ Bands group (Add Band + Paste Band + lazy active AccessibleBandGroups)
        setupActionButton(add_band_button_, "Add Band", bands_group_);
        add_band_button_.setExplicitFocusOrder(1);
        add_band_button_.onClick = [this]() { addNewBand(); };

        setupActionButton(paste_band_button_, "Paste Band", bands_group_);
        paste_band_button_.setExplicitFocusOrder(2);
        paste_band_button_.onClick = [this]() { pasteBand(); };
        addAndMakeVisible(bands_group_);

        // Output Controls
        output_gain_slider_.setOverlayHost(&overlay_host_);
        output_gain_slider_.setValueFormatter(formatSignedDecibels);
        output_group_.addAndMakeVisible(output_gain_slider_);

        gain_scale_slider_.setOverlayHost(&overlay_host_);
        gain_scale_slider_.setValueFormatter(formatPercent);
        output_group_.addAndMakeVisible(gain_scale_slider_);

        setupToggle(static_gain_button_, "Static Gain Compensation", output_group_);
        setupToggle(loudness_match_button_, "Loudness Match", output_group_);
        loudness_match_button_.onClick = [this]() {
            if (syncing_) {
                return;
            }
            if (loudness_match_button_.getToggleState()) {
                p_ref_.getController().setLoudnessMatchON(true);
            } else if (p_ref_.getController().getLoudnessMatchON()) {
                const auto c_diff = static_cast<float>(p_ref_.getController().getLUFSMatcherDiff());
                p_ref_.getController().setLoudnessMatchON(false);
                if (!std::isfinite(c_diff)) {
                    return;
                }
                auto* output_gain_para = p_ref_.parameters_.getParameter(zlp::POutputGain::kID);
                zlpanel::updateValue(output_gain_para, output_gain_para->convertTo0to1(-c_diff));
                auto* agc_para = p_ref_.parameters_.getParameter(zlp::PAutoGain::kID);
                zlpanel::updateValue(agc_para, 0.f);
            }
        };
        setupToggle(auto_gain_button_, "Auto Gain Compensation", output_group_);
        setupToggle(phase_flip_button_, "Phase Flip", output_group_);
        setupComboBox(output_stereo_box_, "Output Stereo Mode", zlp::POutputStereo::kChoices, output_group_);

        lookahead_slider_.setOverlayHost(&overlay_host_);
        lookahead_slider_.setValueFormatter(formatMilliseconds);
        output_group_.addAndMakeVisible(lookahead_slider_);
        addAndMakeVisible(output_group_);

        // Analyzer & Display Controls
        setupToggle(fft_pre_button_, "Pre-EQ Spectrum", analyzer_group_);
        setupToggle(fft_post_button_, "Post-EQ Spectrum", analyzer_group_);
        setupToggle(fft_side_button_, "Sidechain Spectrum", analyzer_group_);
        setupComboBox(fft_speed_box_, "Analyzer Speed", zlstate::PFFTSpeed::kChoices, analyzer_group_);
        setupComboBox(fft_slope_box_, "Analyzer Slope", zlstate::PFFTTilt::kChoices, analyzer_group_);
        setupComboBox(fft_smooth_type_box_, "Analyzer Smooth Type", zlstate::PFFTSmoothType::kChoices, analyzer_group_);
        fft_smooth_type_box_.onChange = [this]() { syncSmoothBoxVisibility(); };
        setupComboBox(fft_smooth_oct_box_, "Analyzer Octave Smoothing", zlstate::PFFTSmoothOCTValue::kChoices,
                      analyzer_group_);
        setupComboBox(fft_smooth_erb_box_, "Analyzer ERB Smoothing", zlstate::PFFTSmoothERBValue::kChoices,
                      analyzer_group_);
        setupToggle(fft_freeze_button_, "Analyzer Freeze", analyzer_group_);
        setupComboBox(fft_stereo_box_, "Analyzer Channel", zlstate::PFFTStereo::kChoices, analyzer_group_);
        setupToggle(collision_button_, "Spectrum Collision", analyzer_group_);

        collision_strength_slider_.setOverlayHost(&overlay_host_);
        collision_strength_slider_.setValueFormatter([](const double v) { return formatPercent(v * 100.0); });
        analyzer_group_.addAndMakeVisible(collision_strength_slider_);

        setupToggle(value_display_button_, "Value Display", analyzer_group_);
        setupToggle(meter_display_button_, "Level Meter", analyzer_group_);
        setupToggle(piano_roll_button_, "Piano Roll", analyzer_group_);
        setupComboBox(eq_max_db_box_, "EQ Display Range", zlstate::PEQMaxDB::kChoices, analyzer_group_);
        addAndMakeVisible(analyzer_group_);

        base_.getSoloWholeIdxTree().addListener(this);
        base_.getPanelValueTree().addListener(this);
        juce::Desktop::getInstance().addFocusChangeListener(this);

        syncFromState();
    }

    AccessibleLayer::~AccessibleLayer() {
        juce::Desktop::getInstance().removeFocusChangeListener(this);
        base_.getPanelValueTree().removeListener(this);
        base_.getSoloWholeIdxTree().removeListener(this);
        overlay_host_.setFocusBannerText({});
        setLookAndFeel(nullptr);
    }

    void AccessibleLayer::resized() {
        const auto bounds = getLocalBounds();
        if (bounds.isEmpty()) {
            return;
        }
        for (auto* group : {&global_group_, &bands_group_, &output_group_, &analyzer_group_}) {
            group->setBounds(bounds);
            layoutChildrenInGroup(*group);
        }
    }

    void AccessibleLayer::syncFromState() {
        {
            const juce::ScopedValueSetter<bool> guard(syncing_, true);
            updater_.updateComponents();
        }

        const auto sample_rate = p_ref_.getAtomicSampleRate();
        if (std::abs(sample_rate - current_sample_rate_) > 1.0) {
            current_sample_rate_ = sample_rate;
            freq_max_ = zlpanel::freq_helper::getSliderMax(sample_rate);
            for (auto& group : band_groups_) {
                if (group != nullptr) {
                    group->updateFreqMax(freq_max_);
                }
            }
        }

        const auto main_mono = base_.mono_inputs.main;
        if (output_stereo_box_.isVisible() == main_mono) {
            output_stereo_box_.setVisible(!main_mono);
            output_group_.setTitle(main_mono ? "Mono Output Controls" : "Output Controls");
        }
        syncActiveBandGroups();
        syncSmoothBoxVisibility();
        syncLoudnessMatchToggle();
        syncUISettingsToggle();
        updateFocusBanner(juce::Component::getCurrentlyFocusedComponent());
    }

    bool AccessibleLayer::focusBoundaryControl(const bool move_to_first) {
        if (!isShowing()) {
            return false;
        }
        if (auto traverser = createKeyboardFocusTraverser()) {
            const auto components = traverser->getAllComponents(this);
            if (!components.empty()) {
                auto* target = move_to_first ? components.front() : components.back();
                if (target != nullptr && target->isShowing() && target->isEnabled()) {
                    target->grabKeyboardFocus();
                    return true;
                }
            }
        }
        return false;
    }

    void AccessibleLayer::syncActiveBandGroups() {
        bool structure_changed = false;
        const auto group_bounds = bands_group_.getLocalBounds();

        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            const auto status = zlpanel::getValue(p_ref_.parameters_, zlp::PFilterStatus::kID + std::to_string(band));
            const bool is_active = (status >= 0.5f);

            if (is_active && band_groups_[band] == nullptr) {
                AccessibleBandGroup::Actions actions{
                    .on_delete_band = [this](const size_t idx) { deleteBand(idx); },
                    .on_split_band = [this](const size_t idx, const zlp::FilterStereo s1, const zlp::FilterStereo s2) {
                        splitBand(idx, s1, s2);
                    },
                    .on_copy_band = [this](const size_t idx) { copyBand(idx); },
                    .on_structure_changed = [this]() {
                        if (auto* handler = getAccessibilityHandler()) {
                            handler->notifyAccessibilityEvent(juce::AccessibilityEvent::structureChanged);
                        }
                    }
                };
                band_groups_[band] = std::make_unique<AccessibleBandGroup>(
                    p_ref_, base_, band, freq_max_, &overlay_host_, std::move(actions));
                band_groups_[band]->setExplicitFocusOrder(static_cast<int>(band + 3));
                bands_group_.addAndMakeVisible(*band_groups_[band]);
                if (!group_bounds.isEmpty()) {
                    band_groups_[band]->setBounds(group_bounds);
                }
                structure_changed = true;
            } else if (!is_active && band_groups_[band] != nullptr) {
                const bool had_focus = band_groups_[band]->hasKeyboardFocus(true);
                bands_group_.removeChildComponent(band_groups_[band].get());
                band_groups_[band].reset();
                structure_changed = true;
                if (had_focus && isShowing()) {
                    const auto next_band = base_.getSelectedBand();
                    if (next_band < zlp::kBandNum && band_groups_[next_band] != nullptr) {
                        band_groups_[next_band]->getPrimaryFocusControl().grabKeyboardFocus();
                    } else {
                        add_band_button_.grabKeyboardFocus();
                    }
                }
            }

            if (band_groups_[band] != nullptr) {
                band_groups_[band]->syncFromState();
            }
        }

        if (structure_changed) {
            if (auto* handler = getAccessibilityHandler()) {
                handler->notifyAccessibilityEvent(juce::AccessibilityEvent::structureChanged);
            }
        }
    }

    void AccessibleLayer::addNewBand() {
        const auto band = zlpanel::band_helper::findOffBand(p_ref_);
        if (band == zlp::kBandNum) {
            announce(*this, "Maximum number of bands reached");
            return;
        }

        const auto selected = base_.getSelectedBand();
        const auto lr_mode = selected < zlp::kBandNum
            ? zlpanel::getValue(p_ref_.parameters_, zlp::PLRMode::kID + std::to_string(selected))
            : 0.f;

        const auto slider_max = static_cast<float>(zlpanel::freq_helper::getSliderMax(p_ref_.getAtomicSampleRate()));
        constexpr std::array<float, 8> kCandidateFreqs{1000.f, 250.f, 4000.f, 100.f, 8000.f, 500.f, 2000.f, 60.f};
        float chosen_freq = 1000.f;
        for (const auto candidate : kCandidateFreqs) {
            if (candidate > slider_max) {
                continue;
            }
            bool occupied = false;
            for (size_t i = 0; i < zlp::kBandNum; ++i) {
                if (band_groups_[i] == nullptr) {
                    continue;
                }
                const auto existing = zlpanel::getValue(p_ref_.parameters_, zlp::PFreq::kID + std::to_string(i));
                if (std::abs(std::log2(std::max(existing, 10.f) / candidate)) < 0.25f) {
                    occupied = true;
                    break;
                }
            }
            if (!occupied) {
                chosen_freq = candidate;
                break;
            }
        }

        const auto suffix = std::to_string(band);
        const std::array ids{
            zlp::PFilterType::kID,
            zlp::PLRMode::kID,
            zlp::POrder::kID,
            zlp::PFreq::kID,
            zlp::PGain::kID,
            zlp::PQ::kID
        };
        const std::array values{
            static_cast<float>(zldsp::filter::FilterType::kPeak),
            lr_mode,
            1.f,
            chosen_freq,
            0.f,
            0.707f
        };
        for (size_t i = 0; i < ids.size(); ++i) {
            auto* para = p_ref_.parameters_.getParameter(ids[i] + suffix);
            zlpanel::updateValue(para, para->convertTo0to1(values[i]));
        }
        zlpanel::band_helper::turnOnOffDynamic(p_ref_, base_, band, false, getCurrentMaxDB());
        auto* status_para = p_ref_.parameters_.getParameter(zlp::PFilterStatus::kID + suffix);
        zlpanel::updateValue(status_para, status_para->convertTo0to1(static_cast<float>(zlp::FilterStatus::kOn)));

        base_.setSelectedBand(band);
        syncActiveBandGroups();
        if (band_groups_[band] != nullptr) {
            if (isShowing()) {
                band_groups_[band]->getPrimaryFocusControl().grabKeyboardFocus();
            }
            announce(*this, "Added " + band_groups_[band]->buildBandSummary());
        }
    }

    void AccessibleLayer::deleteBand(const size_t band) {
        if (band >= zlp::kBandNum) {
            return;
        }
        // Single-band deletion: never remove unrelated lasso-selected bands on the visual graph.
        zlpanel::band_helper::turnOffBand(p_ref_, band);
        base_.getSelectedBandSet().deselect(band);
        if (base_.getSoloWholeIdx() == band || base_.getSoloWholeIdx() == zlp::kBandNum + band) {
            base_.setSoloWholeIdx(2 * zlp::kBandNum);
        }

        const auto band1 = zlpanel::band_helper::findClosestBand<true>(p_ref_, band);
        const auto band2 = zlpanel::band_helper::findClosestBand<false>(p_ref_, band);
        if (band1 < zlp::kBandNum) {
            base_.setSelectedBand(band1);
        } else if (band2 < zlp::kBandNum) {
            base_.setSelectedBand(band2);
        } else {
            base_.setSelectedBand(zlp::kBandNum);
        }

        // Defer destroying band_groups_[band] until after the Delete button's click callback returns.
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<AccessibleLayer>(this), band]() {
            if (safe != nullptr) {
                safe->syncFromState();
                announce(*safe, "Deleted Band " + juce::String(band));
            }
        });
    }

    void AccessibleLayer::splitBand(const size_t band1,
                                    const zlp::FilterStereo stereo1,
                                    const zlp::FilterStereo stereo2) {
        if (band1 >= zlp::kBandNum || base_.mono_inputs.main) {
            return;
        }
        const auto band2 = zlpanel::band_helper::splitBand(p_ref_, band1, stereo1, stereo2);
        if (band2 == zlp::kBandNum) {
            announce(*this, "No free band slot available to split");
            return;
        }
        base_.setSelectedBand(band2);
        syncActiveBandGroups();
        announce(*this, "Split Band " + juce::String(band1) + " into Band " + juce::String(band2));
    }

    void AccessibleLayer::copyBand(const size_t band) {
        if (band >= zlp::kBandNum) {
            return;
        }
        juce::ValueTree tree{"filter_info"};
        juce::ValueTree filter{juce::Identifier{"filter0"}};
        tree.addChild(filter, 0, nullptr);
        zlpanel::band_helper::writeBandToValueTree(p_ref_, band, filter);
        juce::SystemClipboard::copyTextToClipboard(tree.toXmlString());
        announce(*this, "Copied Band " + juce::String(band));
    }

    void AccessibleLayer::pasteBand() {
        const auto tree = juce::ValueTree::fromXml(juce::SystemClipboard::getTextFromClipboard());
        if (!tree.hasType("filter_info")) {
            announce(*this, "Clipboard does not contain a copied band");
            return;
        }
        size_t pasted_count = 0;
        size_t last_pasted = zlp::kBandNum;
        for (size_t i = 0; i < zlp::kBandNum; ++i) {
            const auto filter = tree.getChildWithName(juce::Identifier{"filter" + std::to_string(i)});
            if (!filter.isValid()) {
                break;
            }
            const auto band = zlpanel::band_helper::findOffBand(p_ref_);
            if (band == zlp::kBandNum) {
                break;
            }
            zlpanel::band_helper::applyBandFromValueTree(p_ref_, band, filter);
            last_pasted = band;
            ++pasted_count;
        }
        if (pasted_count > 0 && last_pasted < zlp::kBandNum) {
            base_.setSelectedBand(last_pasted);
            syncActiveBandGroups();
            announce(*this, pasted_count == 1
                                ? ("Pasted Band " + juce::String(last_pasted))
                                : ("Pasted " + juce::String(pasted_count) + " bands"));
        } else {
            announce(*this, "No free band slot available to paste");
        }
    }

    void AccessibleLayer::syncSmoothBoxVisibility() {
        const auto selected_index = fft_smooth_type_box_.getSelectedItemIndex();
        fft_smooth_oct_box_.setVisible(selected_index == 0);
        fft_smooth_erb_box_.setVisible(selected_index != 0);
    }

    void AccessibleLayer::syncLoudnessMatchToggle() {
        const juce::ScopedValueSetter<bool> guard(syncing_, true);
        const auto lm_on = p_ref_.getController().getLoudnessMatchON();
        if (loudness_match_button_.getToggleState() != lm_on) {
            loudness_match_button_.setToggleState(lm_on, juce::dontSendNotification);
        }
    }

    void AccessibleLayer::syncUISettingsToggle() {
        const juce::ScopedValueSetter<bool> guard(syncing_, true);
        const auto open = static_cast<double>(base_.getPanelProperty(zlgui::PanelSettingIdx::kUISettingPanel)) > 0.5;
        if (ui_settings_button_.getToggleState() != open) {
            ui_settings_button_.setToggleState(open, juce::dontSendNotification);
        }
    }

    void AccessibleLayer::updateFocusBanner(juce::Component* focused) {
        if (focused == nullptr || !isParentOf(focused)) {
            overlay_host_.setFocusBannerText({});
            return;
        }

        juce::String context;
        for (auto* parent = focused->getParentComponent(); parent != nullptr && parent != this;
             parent = parent->getParentComponent()) {
            if (auto* band_group = dynamic_cast<AccessibleBandGroup*>(parent)) {
                context = "Band " + juce::String(band_group->getBandIndex());
                break;
            }
            if (parent == &global_group_ || parent == &bands_group_
                || parent == &output_group_ || parent == &analyzer_group_) {
                context = parent->getTitle();
                break;
            }
        }

        juce::String control_text = focused->getTitle();
        if (auto* slider = dynamic_cast<AccessibleSlider*>(focused)) {
            control_text += ": " + slider->getFormattedValue();
        } else if (auto* box = dynamic_cast<juce::ComboBox*>(focused)) {
            control_text += ": " + box->getText();
        } else if (auto* toggle = dynamic_cast<juce::ToggleButton*>(focused)) {
            control_text += toggle->getToggleState() ? ": On" : ": Off";
        }

        overlay_host_.setFocusBannerText(context.isNotEmpty() ? (context + " - " + control_text) : control_text);
    }

    float AccessibleLayer::getCurrentMaxDB() const {
        const auto idx = static_cast<size_t>(std::clamp(
            static_cast<int>(std::round(
                p_ref_.parameters_NA_.getRawParameterValue(zlstate::PEQMaxDB::kID)->load(std::memory_order::relaxed))),
            0, static_cast<int>(zlstate::PEQMaxDB::kChoices.size() - 1)));
        return base_.getCurveDBScale(idx);
    }

    void AccessibleLayer::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) {
        if (tree == base_.getSoloWholeIdxTree()) {
            for (auto& group : band_groups_) {
                if (group != nullptr) {
                    group->syncSoloToggles();
                }
            }
        } else if (tree == base_.getPanelValueTree()
                   && base_.isPanelIdentifier(zlgui::PanelSettingIdx::kUISettingPanel, property)) {
            syncUISettingsToggle();
        }
    }

    void AccessibleLayer::globalFocusChanged(juce::Component* focused_component) {
        updateFocusBanner(focused_component);
    }
}

#endif
