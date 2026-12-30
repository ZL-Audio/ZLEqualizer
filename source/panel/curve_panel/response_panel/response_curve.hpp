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
#include <cassert>
#include <limits>
#include <numbers>
#include <span>
#include "../../../dsp/vector/highway_import.hpp"

namespace zlpanel {
    inline constexpr size_t kResponsePoints = 400;

    /** one value per point on the logarithmic frequency grid */
    using ResponseCurve = std::array<float, kResponsePoints>;

    /**
     * combine the active bands of one channel group
     * @param static_db cached sum of the static bands in decibels
     * @param dynamic_powers squared magnitudes of up to 24 dynamic bands
     * @param sum_db destination for the combined response in decibels
     */
    inline void calculateSumDB(const ResponseCurve& static_db, const std::span<const ResponseCurve> dynamic_powers,
                               ResponseCurve& sum_db) {
        assert(dynamic_powers.size() < std::numeric_limits<float>::max_exponent);
        if (dynamic_powers.empty()) {
            sum_db = static_db;
            return;
        }

        namespace hn = hwy::HWY_NAMESPACE;
        static constexpr hn::ScalableTag<float> d;
        static constexpr size_t lanes = hn::MaxLanes(d);
        static constexpr size_t block_size = 16;
        static_assert(block_size % lanes == 0 && kResponsePoints % block_size == 0);
        const auto min_power = hn::Set(d, 1e-24f);
        const auto to_db = hn::Set(d, static_cast<float>(10.0 * std::numbers::log10e));

        if (dynamic_powers.size() == 1) {
            for (size_t i = 0; i < sum_db.size(); i += lanes) {
                const auto power = hn::Max(hn::LoadU(d, dynamic_powers.front().data() + i), min_power);
                const auto db = hn::LoadU(d, static_db.data() + i);
                hn::StoreU(hn::MulAdd(hn::Log(d, power), to_db, db), d, sum_db.data() + i);
            }
            return;
        }

        static constexpr hn::RebindToSigned<decltype(d)> di;
        static constexpr hn::RebindToUnsigned<decltype(d)> du;
        static constexpr size_t num_vectors = block_size / lanes;
        constexpr auto bias = hwy::MaxExponentField<float>() / 2;
        const auto ln2 = hn::Set(d, std::numbers::ln2_v<float>);
        const auto one = hn::Set(d, 1.f);
        const auto mask = hn::BitCast(d, hn::Set(du, hwy::MantissaMask<float>()));
        const auto biased_exponent = [](const auto x) {
            // clamped powers and their product have a clear sign bit
            return hn::BitCast(di, hn::ShiftRight<hwy::MantissaBits<float>()>(hn::BitCast(du, x)));
        };
        // include the final product when removing the exponent bias
        const auto offset = hn::Set(di, -bias * static_cast<int>(dynamic_powers.size() + 1));
        for (size_t i = 0; i < sum_db.size(); i += block_size) {
            std::array<hn::VFromD<decltype(di)>, num_vectors> exponents;
            std::array<hn::VFromD<decltype(d)>, num_vectors> products;
            exponents.fill(offset);
            products.fill(one);
            for (const auto& input : dynamic_powers) {
                for (size_t j = 0; j < num_vectors; ++j) {
                    const auto power = hn::Max(hn::LoadU(d, input.data() + i + j * lanes), min_power);
                    exponents[j] = hn::Add(exponents[j], biased_exponent(power));
                    products[j] = hn::Mul(products[j], hn::OrAnd(one, power, mask));
                }
            }
            for (size_t j = 0; j < num_vectors; ++j) {
                const auto index = i + j * lanes;
                const auto exponent = hn::Add(exponents[j], biased_exponent(products[j]));
                const auto log_power = hn::MulAdd(hn::ConvertTo(d, exponent), ln2,
                                                  hn::Log(d, hn::OrAnd(one, products[j], mask)));
                const auto db = hn::LoadU(d, static_db.data() + index);
                hn::StoreU(hn::MulAdd(log_power, to_db, db), d, sum_db.data() + index);
            }
        }
    }
}
