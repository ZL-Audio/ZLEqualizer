// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <cmath>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string>

#include <juce_core/juce_core.h>

#include "../panel/helper/value_format.hpp"

namespace zlaccessibility {
    /**
     * units for screen reader values and slider text entry
     * @note kNormalizedPercent converts 50% to 0.5 and leaves a bare 0.5 unchanged
     */
    enum class UnitKind {
        kUnitless,
        kFrequency,
        kDecibels,
        kSignedDecibels,
        kDecibelsPerOctave,
        kMilliseconds,
        kPercent,
        kNormalizedPercent
    };

    namespace detail {
        /**
         * expand a compact K suffix into the corresponding unit for speech and text entry
         */
        inline juce::String withUnit(const juce::String& text, const char* unit, const char* kilo_unit) {
            return text.endsWithChar('K') ? text.dropLastCharacters(1) + kilo_unit : text + unit;
        }
    }

    /**
     * format the compact value for speech, the focus banner and text entry
     * @param format the same numeric formats as the visible control
     * @param unit the slider's unit and sign convention
     * @param value the value in slider units
     */
    inline juce::String formatCompactValue(const zlpanel::value_format::ValueFormat& format,
                                           const UnitKind unit, const double value) {
        const juce::String text(format.compact(unit == UnitKind::kNormalizedPercent ? value * 100.0 : value));
        switch (unit) {
        case UnitKind::kFrequency:
            return detail::withUnit(text, " Hz", " kHz");
        case UnitKind::kMilliseconds:
            return detail::withUnit(text, " ms", " s");
        case UnitKind::kDecibels:
            return text + " dB";
        case UnitKind::kSignedDecibels:
        case UnitKind::kDecibelsPerOctave:
            return (value > 0.0 && text != "0" ? "+" + text : text)
                + (unit == UnitKind::kDecibelsPerOctave ? " dB/oct" : " dB");
        case UnitKind::kPercent:
        case UnitKind::kNormalizedPercent:
            return text + "%";
        case UnitKind::kUnitless:
            return text;
        }
        return text;
    }

    /**
     * parse a slider value and convert any unit suffix before range snapping
     * @param raw_text the text entered by the user or an accessibility client
     * @param unit_kind the slider's native unit and supported suffixes
     * @param custom_parser an optional parser for special input such as note names, tried first
     * @return a finite value in slider units, or std::nullopt for invalid input or overflow
     */
    inline std::optional<double> parseValidatedNumber(
        const juce::String& raw_text,
        const UnitKind unit_kind = UnitKind::kUnitless,
        const std::function<std::optional<double>(const std::string&)>& custom_parser = nullptr) {
        const auto trimmed = raw_text.trim();
        if (trimmed.isEmpty()) {
            return std::nullopt;
        }
        const auto std_text = trimmed.toStdString();
        if (custom_parser) {
            if (const auto custom_val = custom_parser(std_text);
                custom_val.has_value() && std::isfinite(*custom_val)) {
                return custom_val;
            }
        }
        char* end_ptr = nullptr;
        const double value = std::strtod(std_text.c_str(), &end_ptr);
        if (end_ptr == std_text.c_str() || !std::isfinite(value)) {
            return std::nullopt;
        }
        const auto suffix = juce::String(end_ptr).trim().toLowerCase();
        const auto scaled = [value](const double factor) -> std::optional<double> {
            const auto result = value * factor;
            return std::isfinite(result) ? std::optional<double>{result} : std::nullopt;
        };
        switch (unit_kind) {
        case UnitKind::kUnitless:
            return suffix.isEmpty() ? std::optional<double>{value} : std::nullopt;
        case UnitKind::kFrequency:
            if (suffix.isEmpty() || suffix == "hz") {
                return value;
            }
            if (suffix == "k" || suffix == "khz") {
                return scaled(1000.0);
            }
            return std::nullopt;
        case UnitKind::kDecibels:
        case UnitKind::kSignedDecibels:
            return (suffix.isEmpty() || suffix == "db") ? std::optional<double>{value} : std::nullopt;
        case UnitKind::kDecibelsPerOctave:
            return (suffix.isEmpty() || suffix == "db/oct" || suffix == "db/octave")
                ? std::optional<double>{value} : std::nullopt;
        case UnitKind::kMilliseconds:
            if (suffix.isEmpty() || suffix == "ms") {
                return value;
            }
            if (suffix == "s" || suffix == "sec" || suffix == "secs") {
                return scaled(1000.0);
            }
            return std::nullopt;
        case UnitKind::kPercent:
            return (suffix.isEmpty() || suffix == "%") ? std::optional<double>{value} : std::nullopt;
        case UnitKind::kNormalizedPercent:
            if (suffix == "%") {
                return scaled(0.01);
            }
            if (suffix.isEmpty()) {
                return value;
            }
            return std::nullopt;
        }
        return std::nullopt;
    }
}
