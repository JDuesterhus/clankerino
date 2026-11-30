// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/moderation/RepeatMessageTracker.hpp"
#include "Test.hpp"
#include "util/TextSimilarity.hpp"

#include <QDateTime>

using namespace chatterino;

TEST(RepeatMessages, SimilarityIdenticalAndDifferent)
{
    EXPECT_FLOAT_EQ(
        textSimilarity(QStringLiteral("hello"), QStringLiteral("hello"),
                       SimilarityMethod::DiceWithLengthGate, 0.5F),
        1.F);
    EXPECT_FLOAT_EQ(
        textSimilarity(QStringLiteral("hello"), QStringLiteral("hello"),
                       SimilarityMethod::DiceUniqueBigrams, 0.5F),
        1.F);
    EXPECT_FLOAT_EQ(
        textSimilarity(QStringLiteral("abcd"), QStringLiteral("wxyz"),
                       SimilarityMethod::DiceWithLengthGate, 0.8F),
        0.F);
}

TEST(RepeatMessages, SimilarityIgnoresConfiguredCharacters)
{
    const auto left = normalizeForSimilarity("ha ha!", "!");
    const auto right = normalizeForSimilarity("haha", "!");
    EXPECT_EQ(left, QStringLiteral("haha"));
    EXPECT_EQ(right, QStringLiteral("haha"));
    EXPECT_GT(
        textSimilarity(left, right, SimilarityMethod::DiceWithLengthGate, 0.5F),
        0.F);
}

TEST(RepeatMessages, TrackerCountsSimilarMessages)
{
    RepeatMessageTracker tracker;
    RepeatMessageOptions options{
        .enabled = true,
        .minSimilarityPercent = 80,
        .minRepetitions = 2,
        .minLength = 4,
        .windowSeconds = 60,
        .method = SimilarityMethod::DiceWithLengthGate,
    };
    const auto now = QDateTime::fromSecsSinceEpoch(1'700'000'000);
    EXPECT_EQ(tracker.observe("pajlada", "user", "hello there", now, options),
              0);
    EXPECT_EQ(tracker.observe("pajlada", "user", "hello there", now.addSecs(5),
                              options),
              2);
    EXPECT_EQ(tracker.observe("pajlada", "user", "hello there", now.addSecs(6),
                              options),
              3);
    EXPECT_EQ(tracker.observe("pajlada", "user", "something else entirely",
                              now.addSecs(7), options),
              0);
    EXPECT_EQ(tracker.observe("other", "user", "hello there", now.addSecs(8),
                              options),
              0);
    EXPECT_EQ(tracker.observe("pajlada", "other", "hello there", now.addSecs(8),
                              options),
              0);
}

TEST(RepeatMessages, TrackerIgnoresWhitespaceAndOldLines)
{
    RepeatMessageTracker tracker;
    RepeatMessageOptions options{
        .enabled = true,
        .minSimilarityPercent = 100,
        .minRepetitions = 2,
        .minLength = 4,
        .windowSeconds = 10,
        .method = SimilarityMethod::DiceWithLengthGate,
        .ignoredChars = "!",
    };
    const auto now = QDateTime::fromSecsSinceEpoch(1'700'000'000);
    EXPECT_EQ(tracker.observe("chan", "user", "ha ha", now, options), 0);
    EXPECT_EQ(tracker.observe("chan", "user", "haha!", now.addSecs(1), options),
              2);

    EXPECT_EQ(tracker.observe("chan", "user", "haha", now.addSecs(30), options),
              0);
}

TEST(RepeatMessages, TrackerStrictLengthGate)
{
    RepeatMessageTracker strictTracker;
    RepeatMessageOptions strict{
        .enabled = true,
        .minSimilarityPercent = 80,
        .minRepetitions = 2,
        .minLength = 0,
        .windowSeconds = 60,
        .method = SimilarityMethod::DiceWithLengthGate,
    };
    const auto now = QDateTime::fromSecsSinceEpoch(1'700'000'000);
    EXPECT_EQ(strictTracker.observe("chan", "user", "hi", now, strict), 0);
    EXPECT_EQ(strictTracker.observe(
                  "chan", "user",
                  "hello there this is a much longer different sentence",
                  now.addSecs(1), strict),
              0);

    RepeatMessageOptions tooShort = strict;
    tooShort.minLength = 8;
    RepeatMessageTracker lengthTracker;
    EXPECT_EQ(lengthTracker.observe("chan", "user", "short", now, tooShort), 0);
    EXPECT_EQ(lengthTracker.observe("chan", "user", "short", now.addSecs(1),
                                    tooShort),
              0);
}

TEST(RepeatMessages, TrackerRespectsLengthAndDisable)
{
    RepeatMessageTracker tracker;
    RepeatMessageOptions options{
        .enabled = false,
        .minSimilarityPercent = 50,
        .minRepetitions = 1,
        .minLength = 0,
        .windowSeconds = 10,
    };
    const auto now = QDateTime::currentDateTimeUtc();
    EXPECT_EQ(tracker.observe("c", "u", "hello", now, options), 0);

    options.enabled = true;
    options.minLength = 20;
    EXPECT_EQ(tracker.observe("c", "u", "short", now, options), 0);
}

TEST(RepeatMessages, TrackerUsesProvidedTextLength)
{
    RepeatMessageTracker tracker;
    RepeatMessageOptions options{
        .enabled = true,
        .minSimilarityPercent = 80,
        .minRepetitions = 2,
        .minLength = 10,
        .windowSeconds = 60,
        .method = SimilarityMethod::DiceWithLengthGate,
        .ignoredChars = "",
        .textLength = 3,
    };
    const auto now = QDateTime::fromSecsSinceEpoch(1'700'000'000);

    // The raw text is 17 characters long, but the caller measured only 3
    // (e.g. after ignoring emotes), so it does not pass the minimum.
    EXPECT_EQ(
        tracker.observe("chan", "user", "OMEGALUL OMEGALUL", now, options), 0);
    EXPECT_EQ(tracker.observe("chan", "user", "OMEGALUL OMEGALUL",
                              now.addSecs(1), options),
              0);

    // Without the override, the raw length passes the minimum and the
    // repeats are counted again.
    options.textLength = -1;
    EXPECT_EQ(tracker.observe("chan", "user", "OMEGALUL OMEGALUL",
                              now.addSecs(2), options),
              0);
    EXPECT_EQ(tracker.observe("chan", "user", "OMEGALUL OMEGALUL",
                              now.addSecs(3), options),
              2);
}

TEST(RepeatMessages, TrackerKeepsCountingBeyondTheOldLimit)
{
    RepeatMessageTracker tracker;
    RepeatMessageOptions options{
        .enabled = true,
        .minSimilarityPercent = 80,
        .minRepetitions = 2,
        .minLength = 0,
        .windowSeconds = 600,
        .method = SimilarityMethod::DiceWithLengthGate,
    };
    const auto now = QDateTime::fromSecsSinceEpoch(1'700'000'000);

    // The tracker used to keep only 40 samples, so the displayed count could
    // never exceed 41. A user repeating more often than that must keep
    // growing the count as long as the messages are inside the window.
    for (int i = 1; i <= 150; ++i)
    {
        const int count = tracker.observe("chan", "spammer", "forsenE forsenE",
                                          now.addSecs(i), options);
        const int expected = i >= 2 ? i : 0;
        EXPECT_EQ(count, expected) << "message " << i;
    }
}

TEST(RepeatMessages, TrackerCountIgnoresOtherMessagesBetweenRepeats)
{
    RepeatMessageTracker tracker;
    RepeatMessageOptions options{
        .enabled = true,
        .minSimilarityPercent = 80,
        .minRepetitions = 2,
        .minLength = 0,
        .windowSeconds = 600,
        .method = SimilarityMethod::DiceWithLengthGate,
    };
    const auto now = QDateTime::fromSecsSinceEpoch(1'700'000'000);

    int spamCount = 0;
    for (int i = 0; i < 120; ++i)
    {
        if (i % 10 == 5)
        {
            // The user also writes unrelated lines, which must not cap the
            // count of the repeated line.
            tracker.observe("chan", "spammer",
                            QStringLiteral("an unrelated line %1").arg(i),
                            now.addSecs(i), options);
            continue;
        }

        ++spamCount;
        const int count = tracker.observe("chan", "spammer", "forsenE forsenE",
                                          now.addSecs(i), options);
        const int expected = spamCount >= 2 ? spamCount : 0;
        EXPECT_EQ(count, expected) << "message " << i;
    }
    EXPECT_GT(spamCount, 41);
}
