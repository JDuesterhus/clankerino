// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "util/TimeoutPicker.hpp"

#include <QtGlobal>

#include <algorithm>
#include <cmath>

namespace chatterino {

namespace {

/// Twitch's maximum timeout duration (14 days)
constexpr int MAX_TIMEOUT_SECONDS = 14 * 24 * 60 * 60;

// Zone boundaries in picker units, measured from the bottom.
constexpr double ZONE_DELETE_MAX = 22.0;
constexpr double ZONE_PURGE_MAX = 45.0;
constexpr double ZONE_TIMEOUT_MAX = 204.0;

}  // namespace

int timeoutSecondsForAmount(double amountFromBottom)
{
    // Reaches Twitch's 14-day maximum at the top of the timeout zone.
    const auto seconds = std::floor(
        std::pow(1.5, (amountFromBottom - ZONE_PURGE_MAX) / 6.5) * 60.0);
    return std::clamp(static_cast<int>(seconds), 1, MAX_TIMEOUT_SECONDS);
}

QString formatTimeoutDuration(int seconds)
{
    const auto plural = [](int count, const char *one, const char *many) {
        return QStringLiteral("%1 %2").arg(count).arg(count == 1 ? one : many);
    };

    if (seconds / 60 / 60 / 24 > 0)
    {
        return plural(seconds / 60 / 60 / 24, "Day", "Days");
    }
    if (seconds / 60 / 60 > 0)
    {
        return plural(seconds / 60 / 60, "Hour", "Hours");
    }
    return plural(seconds / 60, "Minute", "Minutes");
}

TimeoutPickerState timeoutPickerStateAt(double amountFromBottom,
                                        bool deleteAvailable)
{
    if (amountFromBottom > TIMEOUT_PICKER_HEIGHT || amountFromBottom < 0.0)
    {
        return {TimeoutPickerAction::Cancel, 0, QStringLiteral("CANCEL")};
    }

    if (amountFromBottom >= ZONE_TIMEOUT_MAX)
    {
        return {TimeoutPickerAction::Ban, 0, QStringLiteral("BAN")};
    }

    if (amountFromBottom > ZONE_PURGE_MAX)
    {
        const auto seconds = timeoutSecondsForAmount(amountFromBottom);
        return {TimeoutPickerAction::Timeout, seconds,
                formatTimeoutDuration(seconds)};
    }

    if (amountFromBottom > ZONE_DELETE_MAX)
    {
        return {TimeoutPickerAction::Purge, 1, QStringLiteral("PURGE")};
    }

    if (amountFromBottom > 0.0 && deleteAvailable)
    {
        return {TimeoutPickerAction::Delete, 0, QStringLiteral("DELETE")};
    }

    return {TimeoutPickerAction::Cancel, 0, QStringLiteral("CANCEL")};
}

}  // namespace chatterino
