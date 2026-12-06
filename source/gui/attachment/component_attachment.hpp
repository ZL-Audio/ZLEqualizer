// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace zlgui::attachment {
    namespace detail {
        inline void signalFlag(std::atomic<bool>& flag) noexcept {
            flag.store(true, std::memory_order_release);
        }

        inline bool consumeFlag(std::atomic<bool>& flag) noexcept {
            if (!flag.load(std::memory_order_relaxed)) {
                return false;
            }
            return flag.exchange(false, std::memory_order_acquire);
        }
    }

    class ComponentAttachment {
    public:
        virtual ~ComponentAttachment() = default;

        virtual void updateComponent() = 0;

    protected:
        void signalUpdate(std::atomic<bool>& updater_flag) noexcept {
            detail::signalFlag(update_flag_);
            detail::signalFlag(updater_flag);
        }

        bool checkUpdate() noexcept {
            return detail::consumeFlag(update_flag_);
        }

        class ParameterUpdateGuard {
        public:
            explicit ParameterUpdateGuard(bool& flag) noexcept
                : flag_(flag), previous_value_(flag) {
                flag_ = true;
            }

            ~ParameterUpdateGuard() {
                flag_ = previous_value_;
            }

            ParameterUpdateGuard(const ParameterUpdateGuard&) = delete;
            ParameterUpdateGuard& operator=(const ParameterUpdateGuard&) = delete;
            ParameterUpdateGuard(ParameterUpdateGuard&&) = delete;
            ParameterUpdateGuard& operator=(ParameterUpdateGuard&&) = delete;

        private:
            bool& flag_;
            bool previous_value_;
        };

        [[nodiscard]] ParameterUpdateGuard beginParameterUpdate() noexcept {
            return ParameterUpdateGuard{updating_from_parameter_};
        }

        bool isUpdatingFromParameter() const noexcept {
            return updating_from_parameter_;
        }

    private:
        std::atomic<bool> update_flag_{false};
        bool updating_from_parameter_{false};
    };
}
