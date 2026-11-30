// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "util/TimeoutPicker.hpp"

#include "Test.hpp"
#include "widgets/helper/TimeoutPickerPopup.hpp"

#include <QImage>

using namespace chatterino;

TEST(TimeoutPicker, Zones)
{
    // Outside / invalid positions cancel
    EXPECT_EQ(timeoutPickerStateAt(-1.0).action, TimeoutPickerAction::Cancel);
    EXPECT_EQ(timeoutPickerStateAt(0.0).action, TimeoutPickerAction::Cancel);
    EXPECT_EQ(timeoutPickerStateAt(230.0).action, TimeoutPickerAction::Cancel);

    // Delete zone (0-22, exclusive lower bound)
    EXPECT_EQ(timeoutPickerStateAt(10.0).action, TimeoutPickerAction::Delete);
    EXPECT_EQ(timeoutPickerStateAt(22.0).action, TimeoutPickerAction::Delete);

    // Delete is unavailable when the clicked message has no id
    EXPECT_EQ(timeoutPickerStateAt(10.0, /*deleteAvailable=*/false).action,
              TimeoutPickerAction::Cancel);

    // Purge zone (22-45]
    EXPECT_EQ(timeoutPickerStateAt(22.5).action, TimeoutPickerAction::Purge);
    EXPECT_EQ(timeoutPickerStateAt(45.0).action, TimeoutPickerAction::Purge);
    EXPECT_EQ(timeoutPickerStateAt(45.0).seconds, 1);

    // Timeout zone (45-204)
    EXPECT_EQ(timeoutPickerStateAt(45.5).action, TimeoutPickerAction::Timeout);
    EXPECT_EQ(timeoutPickerStateAt(203.9).action, TimeoutPickerAction::Timeout);

    // Ban zone (>= 204)
    EXPECT_EQ(timeoutPickerStateAt(204.0).action, TimeoutPickerAction::Ban);
    EXPECT_EQ(timeoutPickerStateAt(TIMEOUT_PICKER_HEIGHT).action,
              TimeoutPickerAction::Ban);
}

TEST(TimeoutPicker, DurationFormula)
{
    // floor(1.5 ^ ((amount - 45) / 6.5) * 60), clamped to 14 days
    EXPECT_EQ(timeoutSecondsForAmount(46.0), 63);
    EXPECT_EQ(timeoutSecondsForAmount(45.0), 60);

    // The duration grows monotonically with the distance from purge
    int previous = 0;
    for (double amount = 46.0; amount < 204.0; amount += 1.0)
    {
        const auto seconds = timeoutSecondsForAmount(amount);
        EXPECT_GT(seconds, previous) << "amount " << amount;
        previous = seconds;
    }

    // ... and is clamped to Twitch's maximum of 14 days
    EXPECT_EQ(timeoutSecondsForAmount(204.0), 14 * 24 * 60 * 60);
}

TEST(TimeoutPicker, Formatting)
{
    EXPECT_EQ(formatTimeoutDuration(60), "1 Minute");
    EXPECT_EQ(formatTimeoutDuration(120), "2 Minutes");
    EXPECT_EQ(formatTimeoutDuration(3540), "59 Minutes");
    EXPECT_EQ(formatTimeoutDuration(3600), "1 Hour");
    EXPECT_EQ(formatTimeoutDuration(7200), "2 Hours");
    EXPECT_EQ(formatTimeoutDuration(86400), "1 Day");
    EXPECT_EQ(formatTimeoutDuration(3 * 86400 + 3600), "3 Days");
    EXPECT_EQ(formatTimeoutDuration(14 * 86400), "14 Days");
}

TEST(TimeoutPicker, StateText)
{
    EXPECT_EQ(timeoutPickerStateAt(210.0).text, "BAN");
    EXPECT_EQ(timeoutPickerStateAt(30.0).text, "PURGE");
    EXPECT_EQ(timeoutPickerStateAt(5.0).text, "DELETE");
    EXPECT_EQ(timeoutPickerStateAt(300.0).text, "CANCEL");
}

TEST(TimeoutPicker, PopupConstructs)
{
    // The popup scales the 224 picker units to its size
    TimeoutPickerPopup unscaled(1.0F, true);
    EXPECT_EQ(unscaled.height(), 224);

    TimeoutPickerPopup scaled(2.0F, /*deleteAvailable=*/false);
    EXPECT_EQ(scaled.height(), 448);
}

TEST(TimeoutPicker, PopupDrawsTheCurve)
{
    TimeoutPickerPopup popup(1.0F, true);

    QImage image(popup.size(), QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    popup.render(&image);

    // The background is black and the zone tints are very faint, so only
    // real drawing (the #ACACAC curve) stands out by brightness
    const auto leftmostCurvePixel = [&](int y) {
        for (int x = 0; x < image.width(); ++x)
        {
            if (image.pixelColor(x, y).red() > 100)
            {
                return x;
            }
        }
        return -1;
    };

    // Log of the real duration, eased. Near purge it stays left, near ban
    // it is on the right, and the middle is already well to the right.
    const auto nearPurge = leftmostCurvePixel(224 - 50);
    EXPECT_GE(nearPurge, 0) << "curve missing near the purge boundary";
    EXPECT_LT(nearPurge, 40);

    const auto nearBan = leftmostCurvePixel(224 - 200);
    EXPECT_GT(nearBan, 80) << "curve missing near the ban boundary";

    const auto middle = leftmostCurvePixel(224 - 100);
    EXPECT_GT(middle, 70) << "the curve should bulge right, not be straight";
}
