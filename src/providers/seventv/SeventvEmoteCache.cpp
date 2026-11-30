// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "providers/seventv/SeventvEmoteCache.hpp"

#include <QJsonArray>

namespace chatterino {

std::optional<SeventvCachedChannel> parseSeventvUserCache(
    const QJsonObject &json)
{
    const auto user = json["user"].toObject();
    const auto emoteSet = json["emote_set"].toObject();
    const auto userID = user["id"].toString();
    const auto emoteSetID = emoteSet["id"].toString();
    if (userID.isEmpty() || emoteSetID.isEmpty())
    {
        return std::nullopt;
    }

    size_t connectionIndex = 0;
    for (const auto &connection : user["connections"].toArray())
    {
        if (connection.toObject()["platform"].toString() ==
            QStringLiteral("TWITCH"))
        {
            break;
        }
        ++connectionIndex;
    }

    return SeventvCachedChannel{
        .userID = userID,
        .emoteSetID = emoteSetID,
        .twitchConnectionIndex = connectionIndex,
        .hasEmotes = !emoteSet["emotes"].toArray().isEmpty(),
    };
}

bool shouldSkipSeventvEmoteFetch(bool manualRefresh,
                                 std::optional<qint64> cacheAgeSeconds,
                                 bool cacheUsable)
{
    if (manualRefresh || !cacheUsable || !cacheAgeSeconds.has_value())
    {
        return false;
    }

    return *cacheAgeSeconds < SEVENTV_EMOTE_CACHE_MAX_AGE_SECONDS;
}

bool appendSeventvCachedEmote(QJsonObject &userJson, const QJsonObject &emote)
{
    const auto id = emote["id"].toString();
    if (id.isEmpty() || !emote.contains("name") || !emote.contains("data"))
    {
        return false;
    }

    auto emoteSet = userJson["emote_set"].toObject();
    if (!emoteSet.contains("emotes"))
    {
        return false;
    }

    auto emotes = emoteSet["emotes"].toArray();
    for (const auto &existing : emotes)
    {
        if (existing.toObject()["id"].toString() == id)
        {
            return false;
        }
    }

    emotes.append(emote);
    emoteSet["emotes"] = emotes;
    userJson["emote_set"] = emoteSet;
    return true;
}

bool removeSeventvCachedEmote(QJsonObject &userJson, const QString &emoteID)
{
    if (emoteID.isEmpty())
    {
        return false;
    }

    auto emoteSet = userJson["emote_set"].toObject();
    if (!emoteSet.contains("emotes"))
    {
        return false;
    }

    auto emotes = emoteSet["emotes"].toArray();
    for (auto i = 0; i < emotes.size(); ++i)
    {
        if (emotes.at(i).toObject()["id"].toString() == emoteID)
        {
            emotes.removeAt(i);
            emoteSet["emotes"] = emotes;
            userJson["emote_set"] = emoteSet;
            return true;
        }
    }
    return false;
}

bool renameSeventvCachedEmote(QJsonObject &userJson, const QString &emoteID,
                              const QString &newName)
{
    if (emoteID.isEmpty() || newName.isEmpty())
    {
        return false;
    }

    auto emoteSet = userJson["emote_set"].toObject();
    if (!emoteSet.contains("emotes"))
    {
        return false;
    }

    auto emotes = emoteSet["emotes"].toArray();
    for (auto i = 0; i < emotes.size(); ++i)
    {
        auto emote = emotes.at(i).toObject();
        if (emote["id"].toString() != emoteID)
        {
            continue;
        }
        emote["name"] = newName;
        emotes.replace(i, emote);
        emoteSet["emotes"] = emotes;
        userJson["emote_set"] = emoteSet;
        return true;
    }
    return false;
}

bool replaceSeventvCachedEmoteSet(QJsonObject &userJson,
                                  const QJsonObject &emoteSet)
{
    if (emoteSet["id"].toString().isEmpty() || !emoteSet.contains("emotes"))
    {
        return false;
    }

    userJson["emote_set"] = emoteSet;
    return true;
}

}  // namespace chatterino
