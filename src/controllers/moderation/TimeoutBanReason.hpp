// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include "util/RapidjsonHelpers.hpp"

#include <pajlada/serialize.hpp>
#include <QString>

#include <tuple>

namespace chatterino {

/// A reason that can be used automatically for timeouts and/or bans when the
/// moderator does not provide one.
struct TimeoutBanReason {
    QString text;
    bool timeout = true;
    bool ban = true;

    bool operator==(const TimeoutBanReason &other) const
    {
        return std::tie(this->text, this->timeout, this->ban) ==
               std::tie(other.text, other.timeout, other.ban);
    }
};

}  // namespace chatterino

namespace pajlada {

template <>
struct Serialize<chatterino::TimeoutBanReason> {
    static rapidjson::Value get(const chatterino::TimeoutBanReason &value,
                                rapidjson::Document::AllocatorType &a)
    {
        rapidjson::Value ret(rapidjson::kObjectType);

        chatterino::rj::set(ret, "reason", value.text, a);
        chatterino::rj::set(ret, "timeout", value.timeout, a);
        chatterino::rj::set(ret, "ban", value.ban, a);

        return ret;
    }
};

template <>
struct Deserialize<chatterino::TimeoutBanReason> {
    static chatterino::TimeoutBanReason get(const rapidjson::Value &value,
                                            bool *error = nullptr)
    {
        if (!value.IsObject())
        {
            PAJLADA_REPORT_ERROR(error)
            return {};
        }

        chatterino::TimeoutBanReason reason;
        chatterino::rj::getSafe(value, "reason", reason.text);
        chatterino::rj::getSafe(value, "timeout", reason.timeout);
        chatterino::rj::getSafe(value, "ban", reason.ban);

        return reason;
    }
};

}  // namespace pajlada
