// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include <QString>
#include <QStringView>

namespace chatterino {

/// Bigram similarity used by repeated-message detection (ported from Chatty's
/// repeated-messages moderation feature).
///
/// DiceWithLengthGate rejects pairs whose lengths differ too much before
/// scoring overlapping bigrams (Sørensen–Dice, counting duplicate bigrams).
/// DiceUniqueBigrams ignores how often a bigram repeats and only cares that
/// it appears.
enum class SimilarityMethod : int {
    DiceWithLengthGate = 1,
    DiceUniqueBigrams = 2,
};

/// Drop whitespace and any character listed in `ignoredChars`.
[[nodiscard]] QString normalizeForSimilarity(const QString &text,
                                             const QString &ignoredChars);

/// Score in [0, 1]. Returns 0 when the score is below `minimum`.
[[nodiscard]] float textSimilarity(QStringView a, QStringView b,
                                   SimilarityMethod method, float minimum);

}  // namespace chatterino
