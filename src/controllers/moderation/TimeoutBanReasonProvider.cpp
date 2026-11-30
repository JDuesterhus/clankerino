// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/moderation/TimeoutBanReasonProvider.hpp"

#include "Application.hpp"
#include "singletons/Settings.hpp"

#include <QRandomGenerator>

#include <vector>

namespace chatterino {

namespace {

std::size_t &sequenceIndex(TimeoutBanReasonTarget target)
{
    static std::size_t timeoutIndex = 0;
    static std::size_t banIndex = 0;

    return target == TimeoutBanReasonTarget::Timeout ? timeoutIndex : banIndex;
}

}  // namespace

QString nextTimeoutBanReason(TimeoutBanReasonTarget target)
{
    const auto &settings = *getSettings();
    if (!settings.autoTimeoutBanReasonsEnabled.getValue())
    {
        return {};
    }

    const bool forBan = target == TimeoutBanReasonTarget::Ban;

    std::vector<QString> pool;
    for (const auto &entry : settings.timeoutBanReasons.raw())
    {
        const auto text = entry.text.trimmed();
        if (text.isEmpty())
        {
            continue;
        }
        if (forBan ? entry.ban : entry.timeout)
        {
            pool.emplace_back(text);
        }
    }

    if (pool.empty())
    {
        return {};
    }

    if (settings.autoTimeoutBanReasonsRandom.getValue())
    {
        const auto index =
            QRandomGenerator::global()->bounded(static_cast<int>(pool.size()));
        return pool[static_cast<std::size_t>(index)];
    }

    auto &index = sequenceIndex(target);
    const auto reason = pool[index % pool.size()];
    ++index;
    return reason;
}

void resetTimeoutBanReasonSequence()
{
    sequenceIndex(TimeoutBanReasonTarget::Timeout) = 0;
    sequenceIndex(TimeoutBanReasonTarget::Ban) = 0;
}

QString resolveTimeoutBanReason(const QString &reason,
                                TimeoutBanReasonTarget target)
{
    if (!reason.trimmed().isEmpty())
    {
        return reason;
    }

    return nextTimeoutBanReason(target);
}

}  // namespace chatterino
