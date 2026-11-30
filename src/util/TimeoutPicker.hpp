// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include <QString>

#include <cstdint>

namespace chatterino {

/// The height of the picker in "picker units" (the same 224px the BTTV
/// browser extension uses) - the widget scales this to its actual size
constexpr double TIMEOUT_PICKER_HEIGHT = 224.0;

/// What happens when the picker is hovered/clicked at a given position.
///
/// Ported from BetterTTV's "chat custom timeouts": the closer the cursor is
/// to the top, the longer the timeout; the top-most zone bans, the zones below
/// the timeout area purge (1s timeout) and delete a single message.
enum class TimeoutPickerAction : std::uint8_t {
    /// Outside of any zone (or outside the widget)
    Cancel,
    /// Top zone (~204-224): permanent ban
    Ban,
    /// Main zone (~45-204): timeout with a dynamically computed duration
    Timeout,
    /// Low zone (~22-45): purge (1 second timeout)
    Purge,
    /// Lowest zone (0-22): delete the clicked message
    Delete,
};

struct TimeoutPickerState {
    TimeoutPickerAction action = TimeoutPickerAction::Cancel;
    /// Timeout duration in seconds (0 for the other actions)
    int seconds = 0;
    /// The label to show (e.g. "BAN", "PURGE", "DELETE", "3 Hours",
    /// "CANCEL")
    QString text;
};

/// Maps a distance from the bottom of the picker (in picker units, see
/// `TIMEOUT_PICKER_HEIGHT`) to the action it selects.
///
/// `deleteAvailable` controls whether the delete zone can be selected at
/// all (it needs the id of the clicked message).
TimeoutPickerState timeoutPickerStateAt(double amountFromBottom,
                                        bool deleteAvailable = true);

/// Timeout duration in seconds for a position in the timeout zone:
/// `floor(1.5 ^ ((amount - 45) / 6.5) * 60)`, clamped to Twitch's maximum
/// of 14 days.
int timeoutSecondsForAmount(double amountFromBottom);

/// Formats a duration the way BTTV displays it ("1 Minute", "2 Hours",
/// "3 Days")
QString formatTimeoutDuration(int seconds);

}  // namespace chatterino
