// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/moderation/RepeatMessageTracker.hpp"

#include <algorithm>

namespace chatterino {

namespace {

/// How many samples are kept per channel and user. This has to cover the
/// configured time window for an active user, otherwise the displayed count
/// would stop growing (a single message can be repeated more often than this
/// in a long window, but 1000 covers Twitch's message rate for a 10 minute
/// window even for moderators).
constexpr size_t MAX_SAMPLES_PER_USER = 1000;

/// Memory guard for all users together. Hitting this clears the history, just
/// like exceeding the number of tracked channel/user pairs does.
constexpr size_t MAX_TOTAL_SAMPLES = 200'000;

/// Different channel/user histories that are kept before starting over.
constexpr size_t MAX_HISTORIES = 5000;

}  // namespace

int RepeatMessageTracker::observe(const QString &channel, const QString &user,
                                  const QString &text, const QDateTime &now,
                                  const RepeatMessageOptions &options)
{
    if (!options.enabled || user.isEmpty())
    {
        return 0;
    }

    const int minLength = std::max(0, options.minLength);
    // The caller can pass a length that excludes emote text. By default the
    // raw message length is used, before whitespace and ignored characters are
    // stripped. A short line never counts, even if normalization would change
    // it.
    const int textLength = options.textLength >= 0
                               ? options.textLength
                               : static_cast<int>(text.size());
    if (textLength < minLength)
    {
        return 0;
    }

    const QString normalized =
        normalizeForSimilarity(text, options.ignoredChars);

    const auto minimum =
        std::clamp(options.minSimilarityPercent, 0, 100) / 100.F;
    const int window = std::max(0, options.windowSeconds);
    const QDateTime cutoff = now.addSecs(-static_cast<qint64>(window));

    if (this->history_.size() > MAX_HISTORIES)
    {
        this->clear();
    }
    if (this->totalSamples_ > MAX_TOTAL_SAMPLES)
    {
        // Drop samples that fell out of the window first; only start over if
        // there are still too many samples inside it.
        this->pruneExpired(cutoff);
        if (this->totalSamples_ > MAX_TOTAL_SAMPLES)
        {
            this->clear();
        }
    }

    const Key key{channel.toLower(), user.toLower()};
    auto &samples = this->history_[key];
    const auto expired = std::erase_if(samples, [&](const Sample &sample) {
        return sample.at < cutoff;
    });
    this->totalSamples_ -= expired;

    int similar = 1;
    for (const auto &sample : samples)
    {
        if (sample.length < minLength)
        {
            continue;
        }
        if (textSimilarity(sample.normalized, normalized, options.method,
                           minimum) > 0.F)
        {
            ++similar;
        }
    }

    samples.push_back(Sample{normalized, textLength, now});
    ++this->totalSamples_;
    if (samples.size() > MAX_SAMPLES_PER_USER)
    {
        const auto excess = samples.size() - MAX_SAMPLES_PER_USER;
        samples.erase(samples.begin(),
                      samples.begin() + static_cast<std::ptrdiff_t>(excess));
        this->totalSamples_ -= excess;
    }

    const int required = std::max(1, options.minRepetitions);
    return similar >= required ? similar : 0;
}

void RepeatMessageTracker::clear()
{
    this->history_.clear();
    this->totalSamples_ = 0;
}

void RepeatMessageTracker::pruneExpired(const QDateTime &cutoff)
{
    for (auto it = this->history_.begin(); it != this->history_.end();)
    {
        auto &samples = it->second;
        const auto removed = std::erase_if(samples, [&](const Sample &sample) {
            return sample.at < cutoff;
        });
        this->totalSamples_ -= removed;

        if (samples.empty())
        {
            it = this->history_.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

RepeatMessageTracker &repeatMessageTracker()
{
    static RepeatMessageTracker tracker;
    return tracker;
}

}  // namespace chatterino
