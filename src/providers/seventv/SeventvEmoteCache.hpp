// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include <QJsonObject>
#include <QString>

#include <cstddef>
#include <optional>

namespace chatterino {

/// A full 7TV channel download is skipped when a usable cache is younger than
/// this. Live add/remove/rename still arrives over the 7TV EventAPI and is
/// written back into the cache, so this is not a delay for hot reload.
inline constexpr qint64 SEVENTV_EMOTE_CACHE_MAX_AGE_SECONDS = 24 * 60 * 60;

struct SeventvCachedChannel {
    QString userID;
    QString emoteSetID;
    size_t twitchConnectionIndex = 0;
    bool hasEmotes = false;
};

/// Reads the user id, emote-set id and whether the set has emotes from a
/// cached `GET /v3/users/twitch/:id` document.
[[nodiscard]] std::optional<SeventvCachedChannel> parseSeventvUserCache(
    const QJsonObject &json);

/// True when the automatic refresh should not hit the network.
/// A manual reload always fetches. A missing, stale or empty cache fetches.
[[nodiscard]] bool shouldSkipSeventvEmoteFetch(
    bool manualRefresh, std::optional<qint64> cacheAgeSeconds,
    bool cacheUsable);

/// Appends an active emote object to `emote_set.emotes`. Returns false when
/// the document has no set or the emote is already present.
bool appendSeventvCachedEmote(QJsonObject &userJson, const QJsonObject &emote);

/// Removes the active emote with `emoteID`. Returns false if it was not there.
bool removeSeventvCachedEmote(QJsonObject &userJson, const QString &emoteID);

/// Renames the active emote with `emoteID`. Returns false if it was not there.
bool renameSeventvCachedEmote(QJsonObject &userJson, const QString &emoteID,
                              const QString &newName);

/// Replaces `emote_set` after a live set switch. Returns false if `emoteSet`
/// has no id.
bool replaceSeventvCachedEmoteSet(QJsonObject &userJson,
                                  const QJsonObject &emoteSet);

}  // namespace chatterino
