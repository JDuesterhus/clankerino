// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include "util/TextSimilarity.hpp"

#include <QDateTime>
#include <QHash>
#include <QString>

#include <unordered_map>
#include <vector>

namespace chatterino {

struct RepeatMessageOptions {
    bool enabled = false;
    /// 0-100. A message counts as similar at or above this percent.
    int minSimilarityPercent = 80;
    /// How many similar messages (including the current one) are required.
    int minRepetitions = 2;
    int minLength = 0;
    int windowSeconds = 3600;
    SimilarityMethod method = SimilarityMethod::DiceWithLengthGate;
    QString ignoredChars;
    /// Length used for the minimum-length check. -1 means the raw text length.
    /// Callers can pass a smaller length (e.g. without emote text).
    int textLength = -1;
};

/// Moderator repeat history for one channel and user (ported from Chatty's
/// "Repeated messages" moderation setting).
///
/// This is not the viewer R9K filter. It only counts how many of this user's
/// own recent messages are similar to the one just sent. The returned count
/// includes the current message. Zero means it is not a repeat (detection
/// off, shorter than the minimum, or below the repetition threshold).
/// Length is measured on the raw text. Whitespace and ignored characters are
/// removed only for the comparison.
class RepeatMessageTracker
{
public:
    [[nodiscard]] int observe(const QString &channel, const QString &user,
                              const QString &text, const QDateTime &now,
                              const RepeatMessageOptions &options);

    void clear();

private:
    /// Drops samples older than `cutoff` from every tracked channel/user.
    void pruneExpired(const QDateTime &cutoff);

    struct Sample {
        QString normalized;
        /// Length used for the minimum-length check (raw text length unless the
        /// caller passed a different one, e.g. without emote text).
        int length = 0;
        QDateTime at;
    };

    struct Key {
        QString channel;
        QString user;

        bool operator==(const Key &other) const
        {
            return this->channel == other.channel && this->user == other.user;
        }
    };

    struct KeyHash {
        size_t operator()(const Key &key) const
        {
            return qHash(key.channel) ^ (qHash(key.user) << 1);
        }
    };

    std::unordered_map<Key, std::vector<Sample>, KeyHash> history_;
    /// Number of samples stored across all channel/user histories. Used as a
    /// memory guard so a long session cannot grow the history without bound.
    size_t totalSamples_ = 0;
};

RepeatMessageTracker &repeatMessageTracker();

}  // namespace chatterino
