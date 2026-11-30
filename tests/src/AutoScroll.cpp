// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "widgets/helper/AutoScroll.hpp"

#include "Test.hpp"

using namespace chatterino;

TEST(AutoScroll, WaitsFromTheManualMove)
{
    EXPECT_EQ(autoScrollDelayMs(0, false, false, 0), -1);
    EXPECT_EQ(autoScrollDelayMs(5, true, false, 10000), -1);
    EXPECT_EQ(autoScrollDelayMs(5, false, true, 10000), -1);
    EXPECT_EQ(autoScrollDelayMs(5, false, false, 0), 5000);
    EXPECT_EQ(autoScrollDelayMs(5, false, false, 2000), 3000);
    EXPECT_EQ(autoScrollDelayMs(5, false, false, 5000), 0);
    EXPECT_EQ(autoScrollDelayMs(5, false, false, 9000), 0);
}

TEST(AutoScroll, OnlyManualMovementsRestartTheWait)
{
    EXPECT_TRUE(scrollMovementIsManual(false, false));
    EXPECT_FALSE(scrollMovementIsManual(true, false));
    EXPECT_FALSE(scrollMovementIsManual(false, true));
}
