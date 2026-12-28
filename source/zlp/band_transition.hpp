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
#include <span>

#include "../dsp/filter/iir_filter/tdf/tdf.hpp"
#include "../dsp/filter/iir_filter/svf/svf.hpp"
#include "../dsp/filter/iir_filter/parallel/parallel.hpp"
#include "../dsp/filter/scaled_pass/scaled_pass.hpp"
#include "../dsp/vector/vector.hpp"

namespace zlp {
    /**
     * a short crossfade from the previous state of a band to its current state, which avoids clicks
     * when the band is switched on/off/bypass or changes its type/order.
     * the previous filter is copied together with its state, so that it keeps on sounding during the fade.
     */
    template <size_t kFilterSize>
    class BandTransition {
    public:
        void prepare(const double sample_rate, const size_t max_num_samples) {
            tdf_.prepare(sample_rate, 2, max_num_samples);
            svf_.prepare(sample_rate, 2, max_num_samples);
            parallel_.prepare(sample_rate, 2, max_num_samples);
            scaled_pass_.prepare(sample_rate, 2);
            length_ = std::max(size_t{1}, static_cast<size_t>(std::round(kFadeSeconds * sample_rate)));
            step_ = 1.0 / static_cast<double>(length_);
            cancel();
        }

        void cancel() {
            pos_ = length_;
        }

        [[nodiscard]] bool isActive() const {
            return pos_ < length_;
        }

        /**
         * @return whether the fade starts from the dry signal with the next block, so that the current filter
         * can still change without being heard
         */
        [[nodiscard]] bool isStartingFromDry() const {
            return isActive() && pos_ == 0 && source_ == Source::kDry;
        }

        // fade from the dry signal
        void start() {
            source_ = Source::kDry;
            pos_ = 0;
        }

        // fade from a copy of the filter; the vectors have equal sizes, so that copying does not allocate
        void start(const zldsp::filter::TDF<double, kFilterSize>& filter, const bool is_dynamic) {
            startFrom(tdf_, filter, is_dynamic, Source::kTDF);
        }

        void start(const zldsp::filter::SVF<double, kFilterSize>& filter, const bool is_dynamic) {
            startFrom(svf_, filter, is_dynamic, Source::kSVF);
        }

        void start(const zldsp::filter::Parallel<double, kFilterSize>& filter, const bool is_dynamic) {
            startFrom(parallel_, filter, is_dynamic, Source::kParallel);
        }

        void start(const zldsp::filter::ScaledPass<double>& filter) {
            scaled_pass_ = filter;
            source_ = Source::kScaledPass;
            pos_ = 0;
        }

        /**
         * @return whether the previous filter reads from the dry signal and adds its output to the main signal
         */
        [[nodiscard]] bool isParallel() const {
            return source_ == Source::kParallel && parallel_.getShouldBeParallel();
        }

        /**
         * process the previous filter
         * @return false if it was dry and the buffer is untouched
         */
        bool processPrevious(std::span<double*> buffer, const size_t num_samples) {
            switch (source_) {
            case Source::kDry: {
                return false;
            }
            case Source::kTDF: {
                tdf_.process(buffer, num_samples);
                return true;
            }
            case Source::kSVF: {
                svf_.process(buffer, num_samples);
                return true;
            }
            case Source::kParallel: {
                parallel_.process(buffer, num_samples);
                return true;
            }
            case Source::kScaledPass: {
                scaled_pass_.process(buffer, num_samples);
                return true;
            }
            }
            return false;
        }

        /**
         * fade the change that the current filter made to the main signal in, and the previous change out
         * @param main the main signal, which holds the output of the current filter
         * @param input the main signal before the current filter
         * @param previous the change of the previous filter to the main signal, or nullptr
         */
        void mix(double* HWY_RESTRICT main, const double* HWY_RESTRICT input,
                 const double* HWY_RESTRICT previous, const size_t num_samples) const {
            for (size_t i = 0; i < num_samples; ++i) {
                const auto t = std::min(static_cast<double>(pos_ + i + 1) * step_, 1.0);
                const auto fade = t * t * (3.0 - 2.0 * t);
                auto out = input[i] + fade * (main[i] - input[i]);
                if (previous != nullptr) {
                    out += (1.0 - fade) * previous[i];
                }
                main[i] = out;
            }
        }

        // call once per block after all channels are processed
        void advance(const size_t num_samples) {
            pos_ = std::min(pos_ + num_samples, length_);
        }

    private:
        static constexpr double kFadeSeconds = 0.01;

        enum class Source { kDry, kTDF, kSVF, kParallel, kScaledPass };

        Source source_{Source::kDry};
        zldsp::filter::TDF<double, kFilterSize> tdf_{};
        zldsp::filter::SVF<double, kFilterSize> svf_{};
        zldsp::filter::Parallel<double, kFilterSize> parallel_{};
        zldsp::filter::ScaledPass<double> scaled_pass_{};
        size_t length_{1}, pos_{1};
        double step_{1.0};

        template <typename Filter>
        void startFrom(Filter& target, const Filter& filter, const bool is_dynamic, const Source source) {
            target = filter;
            if (is_dynamic) {
                // hold the coefficients of the last dynamic gain
                target.skipSmooth();
            }
            source_ = source;
            pos_ = 0;
        }
    };
}
