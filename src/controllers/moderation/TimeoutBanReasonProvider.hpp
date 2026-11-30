// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include <QString>

namespace chatterino {

enum class TimeoutBanReasonTarget {
    Timeout,
    Ban,
};

/// Returns the next automatic reason for the given target, or an empty string
/// when automatic reasons are disabled or the matching pool is empty.
///
/// The pools are built from the configured reasons whose "timeout" or "ban"
/// checkbox is checked. Entries with an empty text are ignored. When random
/// selection is disabled, reasons are picked in list order and the sequence
/// wraps around at the end.
QString nextTimeoutBanReason(TimeoutBanReasonTarget target);

/// Resets the in-order sequence. Intended for tests.
void resetTimeoutBanReasonSequence();

/// Returns `reason` unchanged when it is not empty (after trimming
/// whitespace), otherwise the next automatic reason for `target`.
QString resolveTimeoutBanReason(const QString &reason,
                                TimeoutBanReasonTarget target);

}  // namespace chatterino
