// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "mocks/BaseApplication.hpp"
#include "Test.hpp"
#include "widgets/settingspages/ModerationPage.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QStringList>
#include <QTabWidget>

using namespace chatterino;

TEST(SettingsPages, ModerationExposesThePortedModerationSettings)
{
    mock::BaseApplication app;
    ModerationPage page;

    auto *tabs = page.findChild<QTabWidget *>();
    ASSERT_NE(tabs, nullptr);

    QStringList titles;
    for (int i = 0; i < tabs->count(); ++i)
    {
        titles.append(tabs->tabText(i));
    }
    EXPECT_TRUE(titles.contains("Repeated messages"))
        << "tabs: " << titles.join(", ").toStdString();

    bool repeatedMessages = false;
    bool timeoutPicker = false;
    bool ignoreEmotes = false;
    for (const auto *checkbox : page.findChildren<QCheckBox *>())
    {
        if (checkbox->text() == "Detect repeated messages")
        {
            repeatedMessages = true;
        }
        if (checkbox->text() == "Custom timeout picker on username right-click")
        {
            timeoutPicker = true;
        }
        if (checkbox->text() ==
            "Don't count emotes towards the minimum message length")
        {
            ignoreEmotes = true;
        }
    }
    EXPECT_TRUE(repeatedMessages);
    EXPECT_TRUE(timeoutPicker);
    EXPECT_TRUE(ignoreEmotes);
}

TEST(SettingsPages, ModerationExposesTimeoutBanReasons)
{
    mock::BaseApplication app;
    ModerationPage page;

    auto *tabs = page.findChild<QTabWidget *>();
    ASSERT_NE(tabs, nullptr);

    QStringList titles;
    for (int i = 0; i < tabs->count(); ++i)
    {
        titles.append(tabs->tabText(i));
    }
    EXPECT_TRUE(titles.contains("Timeout/Ban Reasons"))
        << "tabs: " << titles.join(", ").toStdString();

    bool enabledCheckbox = false;
    for (const auto *checkbox : page.findChildren<QCheckBox *>())
    {
        if (checkbox->text() ==
            "Use automatic reasons for timeouts and bans without a reason")
        {
            enabledCheckbox = true;
        }
    }
    EXPECT_TRUE(enabledCheckbox);

    bool randomMode = false;
    for (const auto *combo : page.findChildren<QComboBox *>())
    {
        if (combo->findText("Random") >= 0)
        {
            randomMode = true;
        }
    }
    EXPECT_TRUE(randomMode);
}
