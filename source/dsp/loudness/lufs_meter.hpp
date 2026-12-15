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
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <vector>

#include "../vector/vector.hpp"
#include "k_weighting_filter.hpp"

namespace zldsp::loudness {
    template <typename FloatType>
    class LUFSMeter {
    public:
        static constexpr size_t kChunkSize = 128;

        /**
         *
         * @param use_low_pass whether to use an extra lowpass filter at 22,000 Hz
         */
        explicit LUFSMeter(const bool use_low_pass = true) :
            k_weighting_filter_(use_low_pass) {
            histogram_.resize(701);
            histogram_sums_.resize(701);
        }

        void prepare(const double sample_rate, const size_t num_channels) {
            k_weighting_filter_.prepare(sample_rate, num_channels);
            weights_.resize(num_channels);
            for (size_t i = 0; i < num_channels; ++i) {
                weights_[i] = (i == 4 || i == 5) ? FloatType(1.41) : FloatType(1);
            }

            max_idx_ = static_cast<int>(sample_rate * 0.1);
            mean_mul_ = static_cast<FloatType>(2.5 / sample_rate);

            chunk_buffer_.resize(num_channels * kChunkSize);
            chunk_ptrs_.resize(num_channels);
            for (size_t channel = 0; channel < num_channels; ++channel) {
                chunk_ptrs_[channel] = chunk_buffer_.data() + channel * kChunkSize;
            }
            reset();
        }

        void reset() {
            k_weighting_filter_.reset();
            current_idx_ = 0;
            ready_count_ = 0;
            current_sum_square_ = FloatType(0);
            sum_squares_.fill(FloatType(0));
            std::fill(histogram_.begin(), histogram_.end(), FloatType(0));
            std::fill(histogram_sums_.begin(), histogram_sums_.end(), FloatType(0));
        }

        void process(std::span<FloatType*> buffer, const size_t num_samples) {
            const size_t num_channels = std::min(buffer.size(), chunk_ptrs_.size());
            if (num_channels == 0 || max_idx_ <= 0) {
                return;
            }
            const auto chunk_span = std::span<FloatType*>(chunk_ptrs_.data(), num_channels);
            size_t start_idx = 0;
            while (start_idx < num_samples) {
                const size_t until_boundary = static_cast<size_t>(max_idx_ - current_idx_);
                const size_t remaining_input = num_samples - start_idx;
                const size_t chunk_len = std::min({kChunkSize, until_boundary, remaining_input});

                for (size_t channel = 0; channel < num_channels; ++channel) {
                    vector::copy(chunk_ptrs_[channel], buffer[channel] + start_idx, chunk_len);
                }
                k_weighting_filter_.process(chunk_span, chunk_len);
                for (size_t channel = 0; channel < num_channels; ++channel) {
                    current_sum_square_ += vector::sum_sqr(chunk_ptrs_[channel], chunk_len) * weights_[channel];
                }

                start_idx += chunk_len;
                current_idx_ += static_cast<int>(chunk_len);
                if (current_idx_ >= max_idx_) {
                    current_idx_ = 0;
                    update(current_sum_square_);
                    current_sum_square_ = FloatType(0);
                }
            }
        }

        FloatType getIntegratedLoudness() const {
            const auto total_count = vector::sum(histogram_.data(), histogram_.size());
            if (total_count < FloatType(0.5)) {
                return std::numeric_limits<FloatType>::quiet_NaN();
            }
            const auto total_sum = vector::sum(histogram_sums_.data(), histogram_sums_.size());
            const auto total_mean_square = total_sum / total_count;
            const auto total_lufs = FloatType(-0.691) + FloatType(10) * std::log10(total_mean_square);
            if (total_lufs <= FloatType(-60) || total_lufs >= FloatType(9)) {
                return total_lufs;
            } else {
                const auto end_idx = static_cast<size_t>(std::round(-(total_lufs - FloatType(10)) * FloatType(10)));
                const auto sub_count = vector::sum(histogram_.data(), end_idx);
                const auto sub_sum = vector::sum(histogram_sums_.data(), end_idx);
                if (sub_count <= FloatType(0) || sub_sum <= FloatType(0)) {
                    return total_lufs;
                } else {
                    const auto sub_mean_square = sub_sum / sub_count;
                    const auto sub_lufs = FloatType(-0.691) + FloatType(10) * std::log10(sub_mean_square);
                    return sub_lufs;
                }
            }
        }

    private:
        KWeightingFilter<FloatType> k_weighting_filter_;
        std::vector<FloatType> chunk_buffer_;
        std::vector<FloatType*> chunk_ptrs_;
        int current_idx_{0}, max_idx_{0};
        int ready_count_{0};
        FloatType mean_mul_{1};
        FloatType current_sum_square_{0};
        std::array<FloatType, 4> sum_squares_{};

        vector::aligned_vector<FloatType> histogram_{};
        vector::aligned_vector<FloatType> histogram_sums_{};
        std::vector<FloatType> weights_;

        void update(const FloatType sum_square) {
            // shift circular sumSquares
            sum_squares_[0] = sum_squares_[1];
            sum_squares_[1] = sum_squares_[2];
            sum_squares_[2] = sum_squares_[3];
            sum_squares_[3] = sum_square;
            if (ready_count_ < 3) {
                ready_count_ += 1;
                return;
            }
            // calculate the mean square
            const auto mean_square = (
                sum_squares_[0] + sum_squares_[1] + sum_squares_[2] + sum_squares_[3]) * mean_mul_;
            // update histogram
            if (mean_square >= FloatType(1.1724653045822963e-7)) {
                // if greater than -70 LKFS
                const auto lkfs = std::min(-FloatType(0.691) + FloatType(10) * std::log10(mean_square), FloatType(0));
                const auto hist_idx = static_cast<size_t>(std::round(-lkfs * FloatType(10)));
                histogram_[hist_idx] += FloatType(1);
                histogram_sums_[hist_idx] += mean_square;
            }
        }
    };
}
