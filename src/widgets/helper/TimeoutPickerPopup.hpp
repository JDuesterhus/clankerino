// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include "util/TimeoutPicker.hpp"

#include <QWidget>

namespace chatterino {

/// A small popup with a vertical picker that selects a moderation action,
/// ported from BetterTTV's "chat custom timeouts" (right-click a username as
/// a moderator: the closer to the top, the longer the timeout; the very top
/// bans, the bottom zones purge or delete a single message).
class TimeoutPickerPopup : public QWidget
{
    Q_OBJECT

public:
    /// @param scale scale factor so the popup matches the chat font scale
    /// @param deleteAvailable whether the clicked message can be deleted
    ///        (its id is needed)
    TimeoutPickerPopup(float scale, bool deleteAvailable,
                       QWidget *parent = nullptr);

    /// Shows the popup near the given global position
    void openAt(const QPoint &globalPos);

Q_SIGNALS:
    /// Emitted when the user left-clicks the picker. `shiftHeld` mirrors
    /// BTTV's shift-click "use the input field / ask for a reason" behavior
    void actionSelected(chatterino::TimeoutPickerAction action, int seconds,
                        bool shiftHeld);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    /// Picker units (0..TIMEOUT_PICKER_HEIGHT) from the bottom of the popup
    double amountAt(int y) const;
    TimeoutPickerState stateAt(const QPoint &pos) const;

    float scale_;
    bool deleteAvailable_;
    TimeoutPickerState state_;
    int cursorY_ = -1;
};

}  // namespace chatterino
