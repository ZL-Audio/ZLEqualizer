// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "zlp/zlp.hpp"
#include "state/state.hpp"

class PluginProcessor final : public juce::AudioProcessor {
public:
    zlstate::DummyProcessor dummy_processor_;
    juce::AudioProcessorValueTreeState parameters_;
    juce::AudioProcessorValueTreeState parameters_NA_;

    PluginProcessor();

    ~PluginProcessor() override;

    void prepareToPlay(double sample_rate, int samples_per_block) override;

    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processorLayoutsChanged() override;

    [[nodiscard]] zlstate::MonoInputs getMonoInputs() const {
        return getInputRouting().monoInputs();
    }

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override;

    void processBlock(juce::AudioBuffer<double>& buffer, juce::MidiBuffer&) override;

    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override;

    void processBlockBypassed(juce::AudioBuffer<double>& buffer, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;

    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;

    bool producesMidi() const override;

    bool isMidiEffect() const override;

    double getTailLengthSeconds() const override;

    int getNumPrograms() override;

    int getCurrentProgram() override;

    void setCurrentProgram(int index) override;

    const juce::String getProgramName(int index) override;

    void changeProgramName(int, const juce::String&) override;

    void getStateInformation(juce::MemoryBlock& dest_data) override;

    void setStateInformation(const void* data, int size_in_bytes) override;

    bool supportsDoublePrecisionProcessing() const override { return true; }

    zlp::Controller& getController() {
        return controller_;
    }

    double getAtomicSampleRate() const {
        return sample_rate_.load(std::memory_order::relaxed);
    }

private:
    static constexpr size_t kMaxChunkSize = 1024;

    std::array<std::vector<double>, 2> main_buffer_, side_buffer_;
    std::array<double*, 2> main_pointers_{}, side_pointers_{};
    zlp::Controller controller_;
    std::array<std::unique_ptr<zlp::FilterAttach>, zlp::kBandNum> filter_attachments_;
    std::array<std::unique_ptr<zlp::FilterDynamicAttach>, zlp::kBandNum> filter_dynamic_attachments_;
    std::array<std::unique_ptr<zlp::FilterSideAttach>, zlp::kBandNum> filter_side_attachments_;
    zlp::ChoreAttach chore_attachment_;

    enum ChannelLayout {
        kMain1Aux0, kMain1Aux1, kMain1Aux2,
        kMain2Aux0, kMain2Aux1, kMain2Aux2,
        kInvalid
    };

    struct InputRouting {
        ChannelLayout layout;
        bool external_side;

        [[nodiscard]] zlstate::MonoInputs monoInputs() const {
            const bool main = layout == kMain1Aux0 || layout == kMain1Aux1 || layout == kMain1Aux2;
            const bool use_aux = external_side && layout != kMain1Aux0 && layout != kMain2Aux0;
            return {main, use_aux ? (layout == kMain1Aux1 || layout == kMain2Aux1) : main};
        }
    };

    std::atomic<float> &ext_side_, &bypass_;
    std::atomic<ChannelLayout> channel_layout_{kMain2Aux2};

    std::atomic<double> sample_rate_{48000.0};
    std::atomic<bool> has_processed_{false};

    bool update_channel_layout_per_call_{false};

    [[nodiscard]] InputRouting getInputRouting() const {
        return {.layout = channel_layout_.load(std::memory_order::relaxed),
                .external_side = ext_side_.load(std::memory_order::relaxed) > .5f};
    }

    template <bool bypass, typename FloatType>
    void processBlockInternal(juce::AudioBuffer<FloatType>& buffer);

    template <bool bypass>
    void processChunk(juce::AudioBuffer<float>& buffer, int start, size_t num_samples, InputRouting routing);

    template <bool bypass>
    void processChunk(juce::AudioBuffer<double>& buffer, int start, size_t num_samples, InputRouting routing);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor)
};
