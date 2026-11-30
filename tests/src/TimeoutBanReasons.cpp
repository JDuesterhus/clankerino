// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/moderation/TimeoutBanReason.hpp"
#include "controllers/moderation/TimeoutBanReasonModel.hpp"
#include "controllers/moderation/TimeoutBanReasonProvider.hpp"
#include "singletons/Settings.hpp"

#include <gtest/gtest.h>

namespace {

using namespace chatterino;

class TimeoutBanReasonsTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        auto *settings = getSettings();
        this->oldEnabled = settings->autoTimeoutBanReasonsEnabled.getValue();
        this->oldRandom = settings->autoTimeoutBanReasonsRandom.getValue();

        settings->timeoutBanReasons.clear();
        settings->autoTimeoutBanReasonsEnabled = true;
        settings->autoTimeoutBanReasonsRandom = false;
        resetTimeoutBanReasonSequence();
    }

    void TearDown() override
    {
        auto *settings = getSettings();
        settings->timeoutBanReasons.clear();
        settings->autoTimeoutBanReasonsEnabled = this->oldEnabled;
        settings->autoTimeoutBanReasonsRandom = this->oldRandom;
        resetTimeoutBanReasonSequence();
    }

    bool oldEnabled = false;
    bool oldRandom = false;
};

TEST_F(TimeoutBanReasonsTest, Disabled)
{
    getSettings()->autoTimeoutBanReasonsEnabled = false;
    getSettings()->timeoutBanReasons.append(
        TimeoutBanReason{QStringLiteral("reason"), true, true});

    EXPECT_TRUE(
        nextTimeoutBanReason(TimeoutBanReasonTarget::Timeout).isEmpty());
    EXPECT_TRUE(nextTimeoutBanReason(TimeoutBanReasonTarget::Ban).isEmpty());
}

TEST_F(TimeoutBanReasonsTest, EmptyPool)
{
    EXPECT_TRUE(
        nextTimeoutBanReason(TimeoutBanReasonTarget::Timeout).isEmpty());
    EXPECT_TRUE(nextTimeoutBanReason(TimeoutBanReasonTarget::Ban).isEmpty());
}

TEST_F(TimeoutBanReasonsTest, KeepsProvidedReason)
{
    getSettings()->timeoutBanReasons.append(
        TimeoutBanReason{QStringLiteral("automatic"), true, true});

    EXPECT_EQ(resolveTimeoutBanReason(QStringLiteral("manual reason"),
                                      TimeoutBanReasonTarget::Timeout),
              QStringLiteral("manual reason"));
    EXPECT_EQ(resolveTimeoutBanReason(QStringLiteral("  manual reason  "),
                                      TimeoutBanReasonTarget::Ban),
              QStringLiteral("  manual reason  "));
    EXPECT_EQ(resolveTimeoutBanReason(QStringLiteral("   "),
                                      TimeoutBanReasonTarget::Timeout),
              QStringLiteral("automatic"));
    EXPECT_EQ(resolveTimeoutBanReason(QString(), TimeoutBanReasonTarget::Ban),
              QStringLiteral("automatic"));
}

TEST_F(TimeoutBanReasonsTest, SeparatesPools)
{
    auto *settings = getSettings();
    settings->timeoutBanReasons.append(
        TimeoutBanReason{QStringLiteral("timeout only"), true, false});
    settings->timeoutBanReasons.append(
        TimeoutBanReason{QStringLiteral("ban only"), false, true});
    settings->timeoutBanReasons.append(
        TimeoutBanReason{QStringLiteral("both"), true, true});
    settings->timeoutBanReasons.append(
        TimeoutBanReason{QStringLiteral("neither"), false, false});
    settings->timeoutBanReasons.append(
        TimeoutBanReason{QStringLiteral("  "), true, true});

    EXPECT_EQ(nextTimeoutBanReason(TimeoutBanReasonTarget::Timeout),
              QStringLiteral("timeout only"));
    EXPECT_EQ(nextTimeoutBanReason(TimeoutBanReasonTarget::Timeout),
              QStringLiteral("both"));

    EXPECT_EQ(nextTimeoutBanReason(TimeoutBanReasonTarget::Ban),
              QStringLiteral("ban only"));
    EXPECT_EQ(nextTimeoutBanReason(TimeoutBanReasonTarget::Ban),
              QStringLiteral("both"));
}

TEST_F(TimeoutBanReasonsTest, WrapsInOrder)
{
    auto *settings = getSettings();
    settings->timeoutBanReasons.append(
        TimeoutBanReason{QStringLiteral("one"), true, true});
    settings->timeoutBanReasons.append(
        TimeoutBanReason{QStringLiteral("two"), true, true});

    EXPECT_EQ(nextTimeoutBanReason(TimeoutBanReasonTarget::Timeout),
              QStringLiteral("one"));
    EXPECT_EQ(nextTimeoutBanReason(TimeoutBanReasonTarget::Timeout),
              QStringLiteral("two"));
    EXPECT_EQ(nextTimeoutBanReason(TimeoutBanReasonTarget::Timeout),
              QStringLiteral("one"));
}

TEST_F(TimeoutBanReasonsTest, RandomUsesPool)
{
    auto *settings = getSettings();
    settings->autoTimeoutBanReasonsRandom = true;
    settings->timeoutBanReasons.append(
        TimeoutBanReason{QStringLiteral("timeout only"), true, false});
    settings->timeoutBanReasons.append(
        TimeoutBanReason{QStringLiteral("ban only"), false, true});

    for (int i = 0; i < 20; i++)
    {
        const auto timeout =
            nextTimeoutBanReason(TimeoutBanReasonTarget::Timeout);
        const auto ban = nextTimeoutBanReason(TimeoutBanReasonTarget::Ban);

        EXPECT_EQ(timeout, QStringLiteral("timeout only"));
        EXPECT_EQ(ban, QStringLiteral("ban only"));
    }
}

}  // namespace

TEST(TimeoutBanReasonSerialization, RoundTrip)
{
    using namespace chatterino;

    TimeoutBanReason reason{QStringLiteral("spam"), true, false};
    rapidjson::Document doc;
    doc.SetObject();
    chatterino::rj::set(doc, "entry", reason, doc.GetAllocator());

    bool error = false;
    const auto parsed =
        pajlada::Deserialize<TimeoutBanReason>::get(doc["entry"], &error);

    EXPECT_FALSE(error);
    EXPECT_EQ(parsed, reason);
}

TEST(TimeoutBanReasonModel, EditsArePersistedInTheVector)
{
    using namespace chatterino;

    SignalVector<TimeoutBanReason> reasons;
    reasons.append(TimeoutBanReason{QStringLiteral("first"), true, false});

    TimeoutBanReasonModel model(nullptr);
    model.initialize(&reasons);

    ASSERT_EQ(model.rowCount(QModelIndex()), 1);

    const auto banIndex = model.index(0, TimeoutBanReasonModel::Column::Ban);
    ASSERT_TRUE(model.setData(banIndex, static_cast<int>(Qt::Checked),
                              Qt::CheckStateRole));

    ASSERT_EQ(reasons.raw().size(), 1);
    EXPECT_TRUE(reasons.raw()[0].timeout);
    EXPECT_TRUE(reasons.raw()[0].ban);

    const auto textIndex =
        model.index(0, TimeoutBanReasonModel::Column::Reason);
    ASSERT_TRUE(
        model.setData(textIndex, QStringLiteral("changed"), Qt::EditRole));

    ASSERT_EQ(reasons.raw().size(), 1);
    EXPECT_EQ(reasons.raw()[0].text, QStringLiteral("changed"));
}
