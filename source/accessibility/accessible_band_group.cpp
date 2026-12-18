// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY

#include "accessible_band_group.hpp"

#include <algorithm>
#include <cmath>

#include "../panel/helper/band_helper.hpp"
#include "../panel/helper/freq_note.hpp"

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
    }

    AccessibleBandGroup::AccessibleBandGroup(PluginProcessor& p,
                                             zlgui::UIState& base,
                                             const size_t band_index,
                                             const double freq_max,
                                             AccessibleOverlayHost* overlay_host,
                                             Actions actions)
        : p_ref_(p),
          base_(base),
          band_index_(band_index),
          band_suffix_(std::to_string(band_index)),
          actions_(std::move(actions)),
          freq_slider_("Frequency", UnitKind::kFrequency),
          gain_slider_("Gain", UnitKind::kDecibels),
          pass_scale_slider_("Pass Scale Amount", UnitKind::kPercent),
          q_slider_("Q", UnitKind::kUnitless),
          target_gain_slider_("Target Gain", UnitKind::kDecibels),
          threshold_slider_("Absolute Threshold", UnitKind::kDecibels),
          relative_threshold_slider_("Relative Threshold", UnitKind::kDecibels),
          offset_slider_("Auto Threshold Offset", UnitKind::kDecibels),
          knee_slider_("Knee Width", UnitKind::kDecibels),
          knee_scale_slider_("Auto Knee Scale", UnitKind::kPercent),
          attack_slider_("Attack", UnitKind::kMilliseconds),
          release_slider_("Release", UnitKind::kMilliseconds),
          side_freq_slider_("Sidechain Frequency", UnitKind::kFrequency),
          side_q_slider_("Sidechain Q", UnitKind::kUnitless),
          rms_length_slider_("Dynamic RMS Length", UnitKind::kMilliseconds),
          rms_mix_slider_("Dynamic RMS Mix", UnitKind::kPercent),
          dyn_smooth_slider_("Dynamic Smooth", UnitKind::kPercent),
          type_attach_(type_box_, p.parameters_, zlp::PFilterType::kID + band_suffix_, updater_),
          slope_attach_(slope_box_, p.parameters_, zlp::POrder::kID + band_suffix_, updater_),
          stereo_attach_(stereo_box_, p.parameters_, zlp::PLRMode::kID + band_suffix_, updater_),
          gain_attach_(gain_slider_, p.parameters_, zlp::PGain::kID + band_suffix_, updater_),
          target_gain_attach_(target_gain_slider_, p.parameters_, zlp::PTargetGain::kID + band_suffix_, updater_),
          pass_scale_on_attach_(pass_scale_on_button_, p.parameters_, zlp::PPassScaleON::kID + band_suffix_, updater_,
                                juce::dontSendNotification),
          pass_scale_attach_(pass_scale_slider_, p.parameters_, zlp::PPassScaleV::kID + band_suffix_, updater_),
          q_attach_(q_slider_, p.parameters_, zlp::PQ::kID + band_suffix_, updater_),
          dyn_bypass_attach_(dyn_bypass_button_, p.parameters_, zlp::PDynamicBypass::kID + band_suffix_, updater_),
          reference_attach_(reference_box_, p.parameters_, zlp::PThresholdReference::kID + band_suffix_, updater_),
          mode_attach_(mode_box_, p.parameters_, zlp::PThresholdMode::kID + band_suffix_, updater_),
          side_stereo_attach_(side_stereo_box_, p.parameters_, zlp::PSideLRMode::kID + band_suffix_, updater_),
          side_link_attach_(side_link_button_, p.parameters_, zlp::PSideLink::kID + band_suffix_, updater_),
          threshold_attach_(threshold_slider_, p.parameters_, zlp::PAbsoluteThreshold::kID + band_suffix_, updater_),
          relative_threshold_attach_(relative_threshold_slider_, p.parameters_,
                                     zlp::PRelativeThreshold::kID + band_suffix_, updater_),
          offset_attach_(offset_slider_, p.parameters_, zlp::PAutoThresholdOffset::kID + band_suffix_, updater_),
          knee_attach_(knee_slider_, p.parameters_, zlp::PKneeW::kID + band_suffix_, updater_),
          knee_scale_attach_(knee_scale_slider_, p.parameters_, zlp::PAutoKneeScale::kID + band_suffix_, updater_),
          attack_attach_(attack_slider_, p.parameters_, zlp::PAttack::kID + band_suffix_, updater_),
          release_attach_(release_slider_, p.parameters_, zlp::PRelease::kID + band_suffix_, updater_),
          side_type_attach_(side_type_box_, p.parameters_, zlp::PSideFilterType::kID + band_suffix_, updater_),
          side_slope_attach_(side_slope_box_, p.parameters_, zlp::PSideOrder::kID + band_suffix_, updater_),
          side_q_attach_(side_q_slider_, p.parameters_, zlp::PSideQ::kID + band_suffix_, updater_),
          rms_length_attach_(rms_length_slider_, p.parameters_, zlp::PDynamicRMSLength::kID + band_suffix_, updater_),
          rms_mix_attach_(rms_mix_slider_, p.parameters_, zlp::PDynamicRMSMix::kID + band_suffix_, updater_),
          dyn_smooth_attach_(dyn_smooth_slider_, p.parameters_, zlp::PDynamicSmooth::kID + band_suffix_, updater_),
          filter_status_ref_(*p.parameters_.getRawParameterValue(zlp::PFilterStatus::kID + band_suffix_)),
          ftype_ref_(*p.parameters_.getRawParameterValue(zlp::PFilterType::kID + band_suffix_)),
          slope_ref_(*p.parameters_.getRawParameterValue(zlp::POrder::kID + band_suffix_)),
          pass_scale_on_ref_(*p.parameters_.getRawParameterValue(zlp::PPassScaleON::kID + band_suffix_)),
          dynamic_on_ref_(*p.parameters_.getRawParameterValue(zlp::PDynamicON::kID + band_suffix_)),
          side_ftype_ref_(*p.parameters_.getRawParameterValue(zlp::PSideFilterType::kID + band_suffix_)),
          side_slope_ref_(*p.parameters_.getRawParameterValue(zlp::PSideOrder::kID + band_suffix_)) {
        setInterceptsMouseClicks(false, false);
        setFocusContainerType(FocusContainerType::focusContainer);
        setWantsKeyboardFocus(false);

        setupToggle(active_button_, "Band Active", *this);
        active_button_.onClick = [this]() {
            if (syncing_) {
                return;
            }
            zlpanel::updateValue(
                p_ref_.parameters_.getParameter(zlp::PFilterStatus::kID + band_suffix_),
                active_button_.getToggleState() ? 1.f : 0.5f);
        };

        setupToggle(solo_button_, "Band Solo", *this);
        solo_button_.onClick = [this]() {
            if (syncing_) {
                return;
            }
            if (solo_button_.getToggleState()) {
                base_.setSelectedBand(band_index_);
                base_.setSoloWholeIdx(band_index_);
            } else if (base_.getSoloWholeIdx() == band_index_) {
                base_.setSoloWholeIdx(2 * zlp::kBandNum);
            }
        };

        setupComboBox(type_box_, "Filter Type", zlp::PFilterType::kChoices, *this);
        type_box_.onChange = [this]() {
            if (syncing_) {
                return;
            }
            zlpanel::band_helper::handleFilterTypeChange(p_ref_, base_, band_index_, cached_ftype_,
                                                         type_box_.getSelectedItemIndex());
            syncEnableStates();
        };
        setupComboBox(slope_box_, "Filter Slope", zlp::POrder::kChoices, *this);
        setupComboBox(stereo_box_, "Stereo Mode", zlp::PLRMode::kChoices, *this);

        for (auto* slider : {&freq_slider_, &gain_slider_, &pass_scale_slider_, &q_slider_,
                             &target_gain_slider_, &threshold_slider_, &relative_threshold_slider_,
                             &offset_slider_, &knee_slider_, &knee_scale_slider_, &attack_slider_,
                             &release_slider_, &side_freq_slider_, &side_q_slider_,
                             &rms_length_slider_, &rms_mix_slider_, &dyn_smooth_slider_}) {
            slider->setOverlayHost(overlay_host);
        }

        freq_slider_.setValueFormatter(formatFrequency);
        freq_slider_.setCustomStringParser(zlpanel::freq_note::getFrequencyFromNote);
        addAndMakeVisible(freq_slider_);

        gain_slider_.setValueFormatter(formatSignedDecibels);
        addAndMakeVisible(gain_slider_);

        setupToggle(pass_scale_on_button_, "Pass Scale", *this);
        pass_scale_on_button_.setVisible(false);

        pass_scale_slider_.setValueFormatter(formatPercent);
        addChildComponent(pass_scale_slider_);

        q_slider_.setValueFormatter(formatQ);
        addAndMakeVisible(q_slider_);

        setupToggle(dynamic_button_, "Dynamic EQ", *this);
        dynamic_button_.onClick = [this]() {
            if (syncing_) {
                return;
            }
            zlpanel::band_helper::turnOnOffDynamic(p_ref_, base_, band_index_, dynamic_button_.getToggleState(),
                                                   getCurrentMaxDB());
            syncEnableStates();
        };

        // Nested Dynamic EQ subgroup
        target_gain_slider_.setValueFormatter(formatSignedDecibels);
        dynamic_group_.addAndMakeVisible(target_gain_slider_);

        setupToggle(dyn_bypass_button_, "Dynamic Bypass", dynamic_group_);
        setupComboBox(reference_box_, "Threshold Reference", {"Absolute", "Relative"}, dynamic_group_);
        setupComboBox(mode_box_, "Threshold Mode", zlp::PThresholdMode::kChoices, dynamic_group_);
        for (auto* box : {&reference_box_, &mode_box_}) {
            box->onChange = [this]() {
                if (!syncing_) {
                    syncEnableStates();
                }
            };
        }
        setupToggle(side_link_button_, "Sidechain Link", dynamic_group_);
        setupComboBox(side_stereo_box_, "Sidechain Stereo Mode", zlp::PSideLRMode::kChoices, dynamic_group_);
        setupToggle(side_solo_button_, "Sidechain Solo", dynamic_group_);
        side_solo_button_.onClick = [this]() {
            if (syncing_) {
                return;
            }
            if (side_solo_button_.getToggleState()) {
                base_.setSelectedBand(band_index_);
                base_.setSoloWholeIdx(zlp::kBandNum + band_index_);
            } else if (base_.getSoloWholeIdx() == zlp::kBandNum + band_index_) {
                base_.setSoloWholeIdx(2 * zlp::kBandNum);
            }
        };

        threshold_slider_.setValueFormatter(formatDecibels);
        dynamic_group_.addAndMakeVisible(threshold_slider_);
        relative_threshold_slider_.setValueFormatter(formatDecibels);
        dynamic_group_.addAndMakeVisible(relative_threshold_slider_);
        offset_slider_.setValueFormatter(formatSignedDecibels);
        dynamic_group_.addAndMakeVisible(offset_slider_);
        knee_slider_.setValueFormatter(formatDecibels);
        dynamic_group_.addAndMakeVisible(knee_slider_);
        knee_scale_slider_.setValueFormatter(formatPercent);
        dynamic_group_.addAndMakeVisible(knee_scale_slider_);
        attack_slider_.setValueFormatter(formatMilliseconds);
        dynamic_group_.addAndMakeVisible(attack_slider_);
        release_slider_.setValueFormatter(formatMilliseconds);
        dynamic_group_.addAndMakeVisible(release_slider_);

        setupComboBox(side_type_box_, "Sidechain Filter Type",
                      juce::StringArray{"Band Pass", "Low Pass", "High Pass", "All"}, dynamic_group_);
        side_type_box_.onChange = [this]() {
            if (syncing_) {
                return;
            }
            unlinkSidechain();
            const auto side_ftype = side_type_box_.getSelectedItemIndex();
            if (side_ftype == 0 && side_slope_box_.getSelectedId() == 1) {
                side_slope_box_.setSelectedId(2, juce::sendNotificationSync);
            }
            syncEnableStates();
        };
        setupComboBox(side_slope_box_, "Sidechain Slope", zlp::PSideOrder::kChoices, dynamic_group_);

        side_freq_slider_.setValueFormatter(formatFrequency);
        side_freq_slider_.setCustomStringParser(zlpanel::freq_note::getFrequencyFromNote);
        side_freq_slider_.setOnUserEdit([this]() { unlinkSidechain(); });
        dynamic_group_.addAndMakeVisible(side_freq_slider_);

        side_q_slider_.setValueFormatter(formatQ);
        side_q_slider_.setOnUserEdit([this]() { unlinkSidechain(); });
        dynamic_group_.addAndMakeVisible(side_q_slider_);

        rms_length_slider_.setValueFormatter(formatMilliseconds);
        dynamic_group_.addAndMakeVisible(rms_length_slider_);
        rms_mix_slider_.setValueFormatter(formatPercent);
        dynamic_group_.addAndMakeVisible(rms_mix_slider_);
        dyn_smooth_slider_.setValueFormatter(formatPercent);
        dynamic_group_.addAndMakeVisible(dyn_smooth_slider_);
        addChildComponent(dynamic_group_);

        // Band actions
        setupActionButton(invert_gain_button_, "Invert Band Gain", *this);
        invert_gain_button_.onClick = [this]() {
            auto* para1 = p_ref_.parameters_.getParameter(zlp::PGain::kID + band_suffix_);
            zlpanel::updateValue(para1, 1.f - para1->getValue());
            auto* para2 = p_ref_.parameters_.getParameter(zlp::PTargetGain::kID + band_suffix_);
            zlpanel::updateValue(para2, 1.f - para2->getValue());
            juce::AccessibilityHandler::postAnnouncement(
                "Inverted Band " + juce::String(band_index_) + " gain",
                juce::AccessibilityHandler::AnnouncementPriority::medium);
        };

        setupActionButton(split_lr_button_, "Split Band L/R", *this);
        split_lr_button_.onClick = [this]() {
            if (actions_.on_split_band) {
                actions_.on_split_band(band_index_, zlp::FilterStereo::kLeft, zlp::FilterStereo::kRight);
            }
        };

        setupActionButton(split_ms_button_, "Split Band M/S", *this);
        split_ms_button_.onClick = [this]() {
            if (actions_.on_split_band) {
                actions_.on_split_band(band_index_, zlp::FilterStereo::kMid, zlp::FilterStereo::kSide);
            }
        };

        setupActionButton(copy_button_, "Copy Band", *this);
        copy_button_.onClick = [this]() {
            if (actions_.on_copy_band) {
                actions_.on_copy_band(band_index_);
            }
        };

        setupActionButton(delete_button_, "Delete Band", *this);
        delete_button_.onClick = [this]() {
            if (actions_.on_delete_band) {
                actions_.on_delete_band(band_index_);
            }
        };

        updateFreqMax(freq_max);
        syncFromState();
    }

    void AccessibleBandGroup::resized() {
        const auto bounds = getLocalBounds();
        if (bounds.isEmpty()) {
            return;
        }
        for (int i = 0; i < getNumChildComponents(); ++i) {
            if (auto* child = getChildComponent(i)) {
                child->setBounds(bounds);
            }
        }
        for (int i = 0; i < dynamic_group_.getNumChildComponents(); ++i) {
            if (auto* child = dynamic_group_.getChildComponent(i)) {
                child->setBounds(dynamic_group_.getLocalBounds());
            }
        }
    }

    void AccessibleBandGroup::focusOfChildComponentChanged(FocusChangeType) {
        if (hasKeyboardFocus(true) && base_.getSelectedBand() != band_index_) {
            base_.setSelectedBand(band_index_);
        }
    }

    void AccessibleBandGroup::updateFreqMax(const double freq_max) {
        const juce::ScopedValueSetter<bool> guard(syncing_, true);
        const auto range = zlp::getLogMidRange(10.0, freq_max, 1000.0, 0.1);
        freq_attach_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
            freq_slider_, p_ref_.parameters_, zlp::PFreq::kID + band_suffix_, range, updater_);
        side_freq_attach_ = std::make_unique<zlgui::attachment::SliderAttachment<true>>(
            side_freq_slider_, p_ref_.parameters_, zlp::PSideFreq::kID + band_suffix_, range, updater_);
        updater_.updateComponents();
    }

    void AccessibleBandGroup::syncFromState() {
        {
            const juce::ScopedValueSetter<bool> guard(syncing_, true);
            updater_.updateComponents();
        }
        syncEnableStates();
        syncSoloToggles();

        const auto summary = buildBandSummary();
        if (summary != last_summary_) {
            last_summary_ = summary;
            setTitle(summary);
            if (auto* handler = getAccessibilityHandler()) {
                handler->notifyAccessibilityEvent(juce::AccessibilityEvent::titleChanged);
            }
        }
    }

    void AccessibleBandGroup::syncSoloToggles() {
        const juce::ScopedValueSetter<bool> guard(syncing_, true);
        const auto solo_idx = base_.getSoloWholeIdx();
        const auto is_band_solo = (solo_idx == band_index_);
        if (solo_button_.getToggleState() != is_band_solo) {
            solo_button_.setToggleState(is_band_solo, juce::dontSendNotification);
        }
        const auto is_side_solo = (solo_idx == zlp::kBandNum + band_index_);
        if (side_solo_button_.getToggleState() != is_side_solo) {
            side_solo_button_.setToggleState(is_side_solo, juce::dontSendNotification);
        }
    }

    void AccessibleBandGroup::syncEnableStates() {
        const juce::ScopedValueSetter<bool> guard(syncing_, true);

        const auto filter_on = filter_status_ref_.load(std::memory_order::relaxed) > 1.5f;
        if (filter_on != active_button_.getToggleState()) {
            active_button_.setToggleState(filter_on, juce::dontSendNotification);
        }

        const auto ftype = static_cast<int>(std::round(ftype_ref_.load(std::memory_order::relaxed)));
        zlpanel::band_helper::updateSlopeBox(slope_box_, slope_ref_, zlpanel::band_helper::isSlope6Disabled(ftype));
        const auto slope = slope_box_.getSelectedItemIndex();
        const auto gain_enabled = zlpanel::band_helper::isGainFilterType(ftype);
        if (ftype != cached_ftype_ || slope != cached_slope_) {
            cached_ftype_ = ftype;
            cached_slope_ = slope;

            const auto show_pass_scale = (ftype == static_cast<int>(zldsp::filter::kLowPass))
                || (ftype == static_cast<int>(zldsp::filter::kHighPass));

            gain_slider_.setVisible(!show_pass_scale);
            gain_slider_.setEnabled(gain_enabled);
            pass_scale_on_button_.setVisible(show_pass_scale);
            pass_scale_slider_.setVisible(show_pass_scale);

            const auto slope_enabled = (ftype != static_cast<int>(zldsp::filter::kFlatTilt))
                && (ftype != static_cast<int>(zldsp::filter::kFlatGain));
            slope_box_.setEnabled(slope_enabled);
            q_slider_.setEnabled(slope_enabled && slope != 0);
            dynamic_button_.setEnabled(gain_enabled);
        }

        pass_scale_slider_.setEnabled(pass_scale_on_ref_.load(std::memory_order::relaxed) > 0.5f);

        const auto dynamic_on = gain_enabled && dynamic_on_ref_.load(std::memory_order::relaxed) > 0.5f;
        dynamic_button_.setToggleState(dynamic_on, juce::dontSendNotification);
        bool structure_changed = false;
        const auto set_visible = [&](juce::Component& component, const bool visible) {
            if (component.isVisible() != visible) {
                component.setVisible(visible);
                structure_changed = true;
            }
        };
        const auto main_mono = base_.mono_inputs.main;
        set_visible(stereo_box_, !main_mono);
        set_visible(split_lr_button_, !main_mono);
        set_visible(split_ms_button_, !main_mono);
        set_visible(side_stereo_box_, !base_.mono_inputs.side);
        set_visible(dynamic_group_, dynamic_on);
        if (dynamic_on) {
            const auto automatic = mode_box_.getSelectedItemIndex() == 1;
            const auto relative = reference_box_.getSelectedItemIndex() == 1;
            set_visible(threshold_slider_, !automatic && !relative);
            set_visible(relative_threshold_slider_, !automatic && relative);
            set_visible(offset_slider_, automatic);
            set_visible(knee_slider_, !automatic);
            set_visible(knee_scale_slider_, automatic);
        }
        if (structure_changed && actions_.on_structure_changed) {
            actions_.on_structure_changed();
        }

        const auto side_ftype = static_cast<int>(std::round(side_ftype_ref_.load(std::memory_order::relaxed)));
        const auto is_band_pass = side_ftype == 0;
        zlpanel::band_helper::updateSlopeBox(side_slope_box_, side_slope_ref_, is_band_pass);
        if (side_ftype != cached_side_ftype_) {
            cached_side_ftype_ = side_ftype;
            const auto is_all = (side_ftype == zlp::PSideFilterType::kAllI);
            side_slope_box_.setEnabled(!is_all);
            side_q_slider_.setEnabled(is_band_pass);
        }
    }

    juce::String AccessibleBandGroup::buildBandSummary() const {
        const auto status = static_cast<int>(std::round(filter_status_ref_.load(std::memory_order::relaxed)));
        const auto ftype = std::clamp(
            static_cast<int>(std::round(ftype_ref_.load(std::memory_order::relaxed))),
            0, zlp::PFilterType::kChoices.size() - 1);
        const auto order = std::clamp(
            static_cast<int>(std::round(slope_ref_.load(std::memory_order::relaxed))),
            zlpanel::band_helper::isSlope6Disabled(ftype) ? 1 : 0, zlp::POrder::kChoices.size() - 1);
        const auto lr_mode = std::clamp(
            static_cast<int>(std::round(zlpanel::getValue(p_ref_.parameters_, zlp::PLRMode::kID + band_suffix_))),
            0, zlp::PLRMode::kChoices.size() - 1);
        const auto freq = zlpanel::getValue(p_ref_.parameters_, zlp::PFreq::kID + band_suffix_);
        const auto gain = zlpanel::getValue(p_ref_.parameters_, zlp::PGain::kID + band_suffix_);
        const auto q = zlpanel::getValue(p_ref_.parameters_, zlp::PQ::kID + band_suffix_);
        const auto gain_enabled = zlpanel::band_helper::isGainFilterType(ftype);
        const auto dynamic_on = gain_enabled && dynamic_on_ref_.load(std::memory_order::relaxed) > 0.5f;
        const auto pass_scale_on = pass_scale_on_ref_.load(std::memory_order::relaxed) > 0.5f;
        const auto pass_scale_v = zlpanel::getValue(p_ref_.parameters_, zlp::PPassScaleV::kID + band_suffix_);

        juce::String summary = "Band " + juce::String(band_index_) + ", "
            + zlp::PFilterType::kChoices[ftype] + ", "
            + formatFrequency(freq);

        if (gain_enabled) {
            summary += ", " + formatSignedDecibels(gain);
        } else if ((ftype == static_cast<int>(zldsp::filter::kLowPass)
                    || ftype == static_cast<int>(zldsp::filter::kHighPass))
                   && pass_scale_on) {
            summary += ", Scale " + formatPercent(pass_scale_v);
        }

        if (ftype != static_cast<int>(zldsp::filter::kFlatTilt)
            && ftype != static_cast<int>(zldsp::filter::kFlatGain)) {
            if (order != 0) {
                summary += ", Q " + formatQ(q);
            }
            summary += ", " + zlp::POrder::kChoices[order];
        }

        summary += base_.mono_inputs.main ? ", Mono" : ", " + zlp::PLRMode::kChoices[lr_mode];

        if (status == static_cast<int>(zlp::FilterStatus::kBypass)) {
            summary += ", Bypassed";
        }
        if (dynamic_on) {
            summary += ", Dynamic";
            if (base_.mono_inputs.side) {
                summary += ", Mono Sidechain";
            }
        }
        const auto solo_idx = base_.getSoloWholeIdx();
        if (solo_idx == band_index_) {
            summary += ", Solo";
        } else if (solo_idx == zlp::kBandNum + band_index_) {
            summary += ", Sidechain Solo";
        }
        return summary;
    }

    void AccessibleBandGroup::unlinkSidechain() {
        zlpanel::updateValue(p_ref_.parameters_.getParameter(zlp::PSideLink::kID + band_suffix_), 0.f);
    }

    float AccessibleBandGroup::getCurrentMaxDB() const {
        const auto idx = static_cast<size_t>(std::clamp(
            static_cast<int>(std::round(
                p_ref_.parameters_NA_.getRawParameterValue(zlstate::PEQMaxDB::kID)->load(std::memory_order::relaxed))),
            0, static_cast<int>(zlstate::PEQMaxDB::kChoices.size() - 1)));
        return base_.getCurveDBScale(idx);
    }
}

#endif
