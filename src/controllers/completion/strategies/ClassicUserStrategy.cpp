// SPDX-FileCopyrightText: 2023 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/completion/strategies/ClassicUserStrategy.hpp"

namespace chatterino::completion {

void ClassicUserStrategy::apply(const std::vector<UserItem> &items,
                                std::vector<UserItem> &output,
                                const QString &query) const
{
    QString lowerQuery = query.toLower();
    // @name and @@name both complete a username. @@ is a reply prefix.
    while (lowerQuery.startsWith('@'))
    {
        lowerQuery.remove(0, 1);
    }

    for (const auto &item : items)
    {
        if (item.first.startsWith(lowerQuery))
        {
            output.push_back(item);
        }
    }
}
}  // namespace chatterino::completion
