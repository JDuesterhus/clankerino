// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include <algorithm>

namespace chatterino {

/// Milliseconds until chat should jump back to the bottom.
/// Negative means auto-scroll is off for this moment.
///
/// Ported from Chatty's "Scroll to the bottom after inactivity": new messages
/// must not restart the wait, only a manual scrollbar move does.
/// `elapsedMs` is the time since that manual move.
[[nodiscard]] inline int autoScrollDelayMs(int settingSeconds, bool atBottom,
                                           bool paused, long long elapsedMs)
{
    if (settingSeconds <= 0 || atBottom || paused)
    {
        return -1;
    }

    const long long remain =
        static_cast<long long>(settingSeconds) * 1000LL - elapsedMs;
    if (remain <= 0)
    {
        return 0;
    }
    constexpr long long maxDelay = 2'147'483'647LL;
    return static_cast<int>(std::min(remain, maxDelay));
}

/// Message inserts change the scrollbar maximum or page size. The jump back
/// to the bottom is programmatic. Neither of those is the user moving chat.
[[nodiscard]] inline bool scrollMovementIsManual(bool boundsChanged,
                                                 bool programmatic)
{
    return !boundsChanged && !programmatic;
}

}  // namespace chatterino
