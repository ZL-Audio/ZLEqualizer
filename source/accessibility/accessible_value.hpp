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
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string>

#include <juce_core/juce_core.h>

namespace zlaccessibility {
    /**
     * units accepted when parsing slider text
     * @note kNormalizedPercent converts 50% to 0.5 and leaves a bare 0.5 unchanged
     */
    enum class UnitKind {
        kUnitless,
        kFrequency,
        kDecibels,
        kDecibelsPerOctave,
        kMilliseconds,
        kPercent,
        kNormalizedPercent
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
        case UnitKind::kDecibelsPerOctave:
            return (suffix.isEmpty() || suffix == "db/oct" || suffix == "db/octave")
                ? std::optional<double>{value} : std::nullopt;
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
}
