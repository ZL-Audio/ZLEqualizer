// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

namespace zljuce {
    inline constexpr int kVersionHint = 1;

    struct ParameterDefaults {
        static constexpr bool kIsMeta = false;

    protected:
        template <class Attributes>
        static auto getAttributes(const juce::String& name, const bool meta, const bool automatable) {
            return Attributes{}.withLabel(name).withMeta(meta).withAutomatable(automatable);
        }
    };

    template <class T, bool Automatable = true>
    class FloatParameters : public ParameterDefaults {
    public:
        static const juce::RangedAudioParameter& getDefinition() {
            static const juce::String name{T::kName};
            static const juce::AudioParameterFloat definition{
                {T::kID, kVersionHint}, name, T::kRange, T::kDefaultV,
                getAttributes<juce::AudioParameterFloatAttributes>(name, T::kIsMeta, Automatable)
            };
            return definition;
        }

        inline static float convertTo01(const float x) {
            return T::kRange.convertTo0to1(x);
        }
    };

    template <class T, bool Automatable = true>
    class BoolParameters : public ParameterDefaults {
    public:
        static const juce::RangedAudioParameter& getDefinition() {
            static const juce::String name{T::kName};
            static const juce::AudioParameterBool definition{
                {T::kID, kVersionHint}, name, T::kDefaultV,
                getAttributes<juce::AudioParameterBoolAttributes>(name, T::kIsMeta, Automatable)
            };
            return definition;
        }

        inline static float convertTo01(const bool x) {
            return x ? 1.f : 0.f;
        }
    };

    template <class T, bool Automatable = true>
    class ChoiceParameters : public ParameterDefaults {
    public:
        static const juce::RangedAudioParameter& getDefinition() {
            static const juce::String name{T::kName};
            static const juce::AudioParameterChoice definition{
                {T::kID, kVersionHint}, name, T::kChoices, T::kDefaultI,
                getAttributes<juce::AudioParameterChoiceAttributes>(name, T::kIsMeta, Automatable)
            };
            return definition;
        }

        inline static float convertTo01(const int x) {
            return static_cast<float>(x) / static_cast<float>(T::kChoices.size() - 1);
        }
    };

    /**
     * a parameter with its own normalized value and a shared JUCE definition
     * the definition must outlive the parameter
     */
    class Parameter final : public juce::RangedAudioParameter {
    public:
        Parameter(const juce::RangedAudioParameter& definition, const juce::String& id,
                  const juce::String& parameter_name) :
            RangedAudioParameter({id, definition.getVersionHint()}, parameter_name,
                                 juce::AudioProcessorParameterWithIDAttributes()
                                 .withLabel(definition.getLabel())
                                 .withMeta(definition.isMetaParameter())
                                 .withAutomatable(definition.isAutomatable())
                                 .withCategory(definition.getCategory())
                                 .withInverted(definition.isOrientationInverted())),
            definition_(definition), value_(definition.getDefaultValue()) {
        }

        Parameter(const juce::RangedAudioParameter&&, const juce::String&, const juce::String&) = delete;

        const juce::NormalisableRange<float>& getNormalisableRange() const override {
            return definition_.getNormalisableRange();
        }

        float getValue() const override {
            return value_.load(std::memory_order::relaxed);
        }

        void setValue(const float value) override {
            const auto snapped = isBoolean() ? value : convertTo0to1(convertFrom0to1(value));
            value_.store(snapped, std::memory_order::relaxed);
        }

        float getDefaultValue() const override {
            return definition_.getDefaultValue();
        }

        int getNumSteps() const override {
            return definition_.getNumSteps();
        }

        bool isBoolean() const override {
            return definition_.isBoolean();
        }

        bool isDiscrete() const override {
            return definition_.isDiscrete();
        }

        juce::String getText(const float value, const int length) const override {
            return definition_.getText(value, length);
        }

        float getValueForText(const juce::String& text) const override {
            return definition_.getValueForText(text);
        }

    private:
        const juce::RangedAudioParameter& definition_;
        std::atomic<float> value_;
    };

    template <class T>
    auto globalParameter(T& definition) {
        return std::make_unique<Parameter>(definition, definition.paramID, definition.name);
    }

    template <class T>
    auto globalParameter() {
        return globalParameter(T::getDefinition());
    }

    template <class... Parameters>
    auto makeGlobalLayout() {
        return juce::AudioProcessorValueTreeState::ParameterLayout{
            globalParameter<Parameters>()...
        };
    }

    /**
     * append the same group index to each parameter ID and name
     * @tparam NumGroups the number of groups sharing the parameter definitions
     */
    template <size_t NumGroups>
    class IndexedParameters {
    public:
        explicit IndexedParameters(const size_t index) :
            index_(index) {
            jassert(index < NumGroups);
        }

        template <class T>
        auto make() const {
            struct Names {
                juce::String id, name;
            };
            static const auto names = [] {
                const auto& definition = T::getDefinition();
                std::array<Names, NumGroups> result;
                for (size_t i = 0; i < NumGroups; ++i) {
                    const auto suffix = juce::String(i);
                    result[i] = {definition.paramID + suffix, definition.name + suffix};
                }
                return result;
            }();
            const auto& [id, name] = names[index_];
            return std::make_unique<Parameter>(T::getDefinition(), id, name);
        }

    private:
        const size_t index_;
    };
}
