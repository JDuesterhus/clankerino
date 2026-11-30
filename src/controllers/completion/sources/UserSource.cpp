// SPDX-FileCopyrightText: 2023 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/completion/sources/UserSource.hpp"

#include "Application.hpp"
#include "controllers/accounts/AccountController.hpp"
#include "controllers/completion/sources/Helpers.hpp"
#include "messages/Message.hpp"
#include "providers/twitch/TwitchAccount.hpp"
#include "providers/twitch/TwitchChannel.hpp"
#include "singletons/Settings.hpp"
#include "util/Helpers.hpp"
#include "widgets/splits/InputCompletionItem.hpp"

#include <QSet>

namespace chatterino::completion {

UserSource::UserSource(const Channel *channel,
                       std::unique_ptr<UserStrategy> strategy,
                       ActionCallback callback, bool prependAt)
    : channel_(channel)
    , strategy_(std::move(strategy))
    , callback_(std::move(callback))
    , prependAt_(prependAt)
{
    this->initializeFromChannel(channel);
}

void UserSource::update(const QString &query)
{
    this->leadingAts_ = 0;
    while (this->leadingAts_ < query.size() && query[this->leadingAts_] == '@')
    {
        ++this->leadingAts_;
    }

    this->output_.clear();
    if (this->strategy_)
    {
        // @@ only offers people who still have a replyable message. A normal
        // @mention keeps the full recent-chatter list.
        if (this->leadingAts_ >= 2)
        {
            const auto replyable = this->replyableUsers();
            this->strategy_->apply(replyable, this->output_, query);
        }
        else
        {
            this->strategy_->apply(this->items_, this->output_, query);
        }
    }
}

std::vector<UserItem> UserSource::replyableUsers() const
{
    std::vector<UserItem> users;
    if (this->channel_ == nullptr)
    {
        return users;
    }

    QSet<QString> seen;
    const auto snapshot = this->channel_->getMessageSnapshot();
    for (auto it = snapshot.rbegin(); it != snapshot.rend(); ++it)
    {
        const auto &message = *it;
        if (message == nullptr || message->id.isEmpty() ||
            message->loginName.isEmpty())
        {
            continue;
        }
        const auto status = message->isReplyable();
        if (status != Message::ReplyStatus::Replyable &&
            status != Message::ReplyStatus::ReplyableWithThread)
        {
            continue;
        }
        const auto key = message->loginName.toLower();
        if (seen.contains(key))
        {
            continue;
        }
        seen.insert(key);
        const QString shown = message->displayName.isEmpty()
                                  ? message->loginName
                                  : message->displayName;
        users.emplace_back(key, shown);
    }
    return users;
}

void UserSource::addToListModel(GenericListModel &model, size_t maxCount) const
{
    addVecToListModel(this->output_, model, maxCount,
                      [this](const UserItem &user) {
                          return std::make_unique<InputCompletionItem>(
                              nullptr, user.second, this->callback_);
                      });
}

void UserSource::addToStringList(QStringList &list, size_t maxCount,
                                 bool isFirstWord) const
{
    bool mentionComma = getSettings()->mentionUsersWithComma;
    addVecToStringList(this->output_, list, maxCount,
                       [this, isFirstWord, mentionComma](const UserItem &user) {
                           // @@name is a reply. A trailing comma would be parsed as part of
                           // the username, so the reply would not find that user.
                           if (this->leadingAts_ >= 2)
                           {
                               return QString(this->leadingAts_, u'@') +
                                      user.second + QStringLiteral(" ");
                           }
                           const auto userMention = formatUserMention(
                               user.second, isFirstWord, mentionComma);
                           QString strTemplate = this->prependAt_
                                                     ? QStringLiteral("@%1 ")
                                                     : QStringLiteral("%1 ");
                           return strTemplate.arg(userMention);
                       });
}

void UserSource::initializeFromChannel(const Channel *channel)
{
    if (channel->getType() == Channel::Type::TwitchWhispers)
    {
        const auto currentUser = getApp()->getAccounts()->twitch.getCurrent();
        this->items_.reserve(currentUser->whisperUsers().size());
        for (const auto &user : currentUser->whisperUsers())
        {
            this->items_.emplace_back(user, user);
        }
        return;
    }

    const auto *tc = dynamic_cast<const TwitchChannel *>(channel);
    if (!tc)
    {
        return;
    }

    this->items_ = tc->accessChatters()->all();

    if (getSettings()->alwaysIncludeBroadcasterInUserCompletions)
    {
        auto it = std::find_if(this->items_.begin(), this->items_.end(),
                               [tc](const UserItem &user) {
                                   return user.first == tc->getName();
                               });

        if (it == this->items_.end())
        {
            this->items_.emplace_back(tc->getName(), tc->getDisplayName());
        }
    }
}

const std::vector<UserItem> &UserSource::output() const
{
    return this->output_;
}

}  // namespace chatterino::completion
