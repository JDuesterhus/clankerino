// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "providers/seventv/SeventvEmoteCache.hpp"

#include <gtest/gtest.h>
#include <QJsonArray>
#include <QJsonObject>

using namespace chatterino;

namespace {

QJsonObject userDocument(bool withEmotes)
{
    QJsonArray emotes;
    if (withEmotes)
    {
        emotes.append(QJsonObject{
            {QStringLiteral("id"), QStringLiteral("emote-1")},
            {QStringLiteral("name"), QStringLiteral("KEKW")},
            {QStringLiteral("data"), QJsonObject{}},
        });
    }

    return QJsonObject{
        {QStringLiteral("user"),
         QJsonObject{{QStringLiteral("id"), QStringLiteral("user-1")},
                     {QStringLiteral("connections"),
                      QJsonArray{QJsonObject{{QStringLiteral("platform"),
                                              QStringLiteral("TWITCH")}}}}}},
        {QStringLiteral("emote_set"),
         QJsonObject{
             {QStringLiteral("id"), QStringLiteral("set-1")},
             {QStringLiteral("emotes"), emotes},
         }},
    };
}

QJsonObject activeEmote(const QString &id, const QString &name)
{
    return QJsonObject{
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("data"), QJsonObject{{QStringLiteral("name"), name}}},
    };
}

}  // namespace

TEST(SeventvEmoteCache, ParseRequiresUserAndSet)
{
    EXPECT_FALSE(parseSeventvUserCache(QJsonObject{}).has_value());

    const auto parsed = parseSeventvUserCache(userDocument(true));
    ASSERT_TRUE(parsed.has_value());
    EXPECT_EQ(parsed->userID, QStringLiteral("user-1"));
    EXPECT_EQ(parsed->emoteSetID, QStringLiteral("set-1"));
    EXPECT_EQ(parsed->twitchConnectionIndex, 0);
    EXPECT_TRUE(parsed->hasEmotes);
    EXPECT_FALSE(parseSeventvUserCache(userDocument(false))->hasEmotes);
}

TEST(SeventvEmoteCache, SkipFetchOnlyForAFreshUsableCache)
{
    EXPECT_FALSE(shouldSkipSeventvEmoteFetch(true, 0, true));
    EXPECT_FALSE(shouldSkipSeventvEmoteFetch(false, std::nullopt, true));
    EXPECT_FALSE(shouldSkipSeventvEmoteFetch(false, 10, false));
    EXPECT_TRUE(shouldSkipSeventvEmoteFetch(false, 60, true));
    EXPECT_TRUE(shouldSkipSeventvEmoteFetch(
        false, SEVENTV_EMOTE_CACHE_MAX_AGE_SECONDS - 1, true));
    EXPECT_FALSE(shouldSkipSeventvEmoteFetch(
        false, SEVENTV_EMOTE_CACHE_MAX_AGE_SECONDS, true));
    // A file timestamp in the future still counts as fresh.
    EXPECT_TRUE(shouldSkipSeventvEmoteFetch(false, -5, true));
}

TEST(SeventvEmoteCache, LiveUpdatesPatchTheCachedDocument)
{
    auto doc = userDocument(true);

    EXPECT_TRUE(appendSeventvCachedEmote(
        doc,
        activeEmote(QStringLiteral("emote-2"), QStringLiteral("OMEGALUL"))));
    EXPECT_FALSE(appendSeventvCachedEmote(
        doc,
        activeEmote(QStringLiteral("emote-2"), QStringLiteral("OMEGALUL"))));
    EXPECT_EQ(doc[QStringLiteral("emote_set")]
                  .toObject()[QStringLiteral("emotes")]
                  .toArray()
                  .size(),
              2);

    EXPECT_TRUE(renameSeventvCachedEmote(doc, QStringLiteral("emote-2"),
                                         QStringLiteral("OMEGALUL2")));
    EXPECT_EQ(doc[QStringLiteral("emote_set")]
                  .toObject()[QStringLiteral("emotes")]
                  .toArray()
                  .at(1)
                  .toObject()[QStringLiteral("name")]
                  .toString(),
              QStringLiteral("OMEGALUL2"));

    EXPECT_TRUE(removeSeventvCachedEmote(doc, QStringLiteral("emote-1")));
    EXPECT_FALSE(removeSeventvCachedEmote(doc, QStringLiteral("missing")));
    EXPECT_EQ(doc[QStringLiteral("emote_set")]
                  .toObject()[QStringLiteral("emotes")]
                  .toArray()
                  .size(),
              1);

    const QJsonObject replacement{
        {QStringLiteral("id"), QStringLiteral("set-2")},
        {QStringLiteral("name"), QStringLiteral("new")},
        {QStringLiteral("emotes"), QJsonArray{}},
    };
    EXPECT_TRUE(replaceSeventvCachedEmoteSet(doc, replacement));
    EXPECT_EQ(doc[QStringLiteral("emote_set")]
                  .toObject()[QStringLiteral("id")]
                  .toString(),
              QStringLiteral("set-2"));
    EXPECT_FALSE(replaceSeventvCachedEmoteSet(doc, QJsonObject{}));
}
