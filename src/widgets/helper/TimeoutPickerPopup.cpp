// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "widgets/helper/TimeoutPickerPopup.hpp"

#include "util/TimeoutPicker.hpp"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QScreen>

#include <algorithm>
#include <cmath>

namespace chatterino {

namespace {

constexpr int POPUP_WIDTH = 120;

}  // namespace

TimeoutPickerPopup::TimeoutPickerPopup(float scale, bool deleteAvailable,
                                       QWidget *parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint)
    , scale_(std::max(0.5F, scale))
    , deleteAvailable_(deleteAvailable)
    , state_(timeoutPickerStateAt(-1.0, deleteAvailable))
{
    this->setAttribute(Qt::WA_DeleteOnClose);
    this->setAttribute(Qt::WA_TranslucentBackground);
    this->setFocusPolicy(Qt::StrongFocus);
    this->setMouseTracking(true);
    this->setFixedSize(static_cast<int>(POPUP_WIDTH * this->scale_),
                       static_cast<int>(TIMEOUT_PICKER_HEIGHT * this->scale_));
}

void TimeoutPickerPopup::openAt(const QPoint &globalPos)
{
    // Place the popup next to the cursor like BTTV does, keeping it on
    // screen
    auto pos = globalPos - QPoint(this->width() + 8, this->height() / 2);
    if (auto *screen = this->screen())
    {
        const auto available = screen->availableGeometry();
        pos.setX(std::clamp(pos.x(), available.left(),
                            available.right() - this->width()));
        pos.setY(std::clamp(pos.y(), available.top(),
                            available.bottom() - this->height()));
    }

    this->move(pos);
    this->show();
    this->setFocus(Qt::MouseFocusReason);
}

double TimeoutPickerPopup::amountAt(int y) const
{
    return (static_cast<double>(this->height()) - y) / this->scale_;
}

TimeoutPickerState TimeoutPickerPopup::stateAt(const QPoint &pos) const
{
    return timeoutPickerStateAt(this->amountAt(pos.y()),
                                this->deleteAvailable_);
}

void TimeoutPickerPopup::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // Same look as the tooltip shown when hovering a channel title: a black
    // semi-transparent background with white text in every theme, and hard
    // (non-rounded) edges like the rest of the interface
    const QColor background(0, 0, 0, 216);
    const QColor foreground(255, 255, 255);

    painter.setPen(Qt::NoPen);
    painter.setBrush(background);
    painter.drawRect(this->rect());

    const auto scaled = [this](double amount) {
        return static_cast<int>(amount * this->scale_);
    };
    const auto bandTop = [this, &scaled](double zoneTop) {
        return this->height() - scaled(zoneTop);
    };

    // Zone highlighting for the currently hovered zone. Ban keeps its red.
    // Timeout, purge and delete use the former delete gray as the default
    // highlight. The cancel/no-hover state keeps the old default: no overlay.
    const QColor defaultZoneColor(160, 160, 160, 64);
    const QColor banZoneColor(255, 60, 60, 64);

    if (this->state_.action == TimeoutPickerAction::Ban)
    {
        painter.setBrush(banZoneColor);
        painter.drawRect(this->rect());
    }
    else if (this->state_.action != TimeoutPickerAction::Cancel)
    {
        painter.setBrush(defaultZoneColor);
        painter.drawRect(this->rect());
    }

    // Permanent shading of the fixed zones (BTTV shades the ban, purge and
    // delete bands); on the black background a light tint is readable
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 255, 255, 22));
    painter.drawRect(0, 0, this->width(), bandTop(204.0));
    painter.drawRect(0, bandTop(45.0), this->width(),
                     bandTop(22.0) - bandTop(45.0));
    painter.drawRect(0, bandTop(22.0), this->width(),
                     this->height() - bandTop(22.0));

    // Zone separators (like the BTTV picker's bands)
    painter.setPen(QPen(foreground, 1, Qt::SolidLine));
    for (const auto zoneTop : {45.0, 204.0})
    {
        const auto y = bandTop(zoneTop);
        painter.drawLine(0, y, this->width(), y);
    }

    // Guide across the timeout zone. x is the log of the duration this
    // height will apply, eased so a minute and an hour stay apart instead
    // of collapsing into a straight diagonal. Left is one minute, right is
    // 14 days. A linear plot of the seconds is not readable.
    {
        constexpr double zoneBottom = 45.0;
        constexpr double zoneTop = 204.0;
        constexpr double visualEase = 0.4;
        const auto logMin = std::log(
            static_cast<double>(timeoutSecondsForAmount(zoneBottom)));
        const auto logMax =
            std::log(static_cast<double>(timeoutSecondsForAmount(zoneTop)));
        const auto logSpan = std::max(1e-9, logMax - logMin);
        const auto margin = 2.0 * this->scale_;
        const auto usable = std::max(
            1.0, static_cast<double>(this->width()) - 2.0 * margin);

        QPainterPath curve;
        for (int amount = static_cast<int>(zoneBottom);
             amount <= static_cast<int>(zoneTop); ++amount)
        {
            const auto seconds =
                static_cast<double>(timeoutSecondsForAmount(amount));
            const auto u = (std::log(seconds) - logMin) / logSpan;
            const auto x = margin + std::pow(u, visualEase) * usable;
            const auto y = static_cast<double>(bandTop(amount));
            if (amount == static_cast<int>(zoneBottom))
            {
                curve.moveTo(x, y);
            }
            else
            {
                curve.lineTo(x, y);
            }
        }

        painter.setPen(QPen(QColor(0xAC, 0xAC, 0xAC, 200), 1.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(curve);
    }

    // Zone labels
    QFont labelFont = this->font();
    labelFont.setBold(true);
    painter.setFont(labelFont);
    painter.setPen(foreground);

    const auto drawCentered = [&](const QString &text, int yFrom, int yTo,
                                  bool bold) {
        QFont font = this->font();
        font.setBold(bold);
        painter.setFont(font);
        painter.drawText(QRect(0, yFrom, this->width(), yTo - yFrom),
                         Qt::AlignCenter, text);
    };

    drawCentered(QStringLiteral("BAN"), 0, bandTop(204.0), true);
    drawCentered(QStringLiteral("PURGE"), bandTop(45.0), bandTop(22.0), true);
    drawCentered(QStringLiteral("DELETE"), bandTop(22.0), this->height(), true);

    // The currently selected action/duration (BTTV shows this in the middle)
    const auto textColor = this->state_.action == TimeoutPickerAction::Cancel
                               ? foreground.darker(150)
                               : foreground;
    painter.setPen(textColor);
    drawCentered(this->state_.text, bandTop(204.0), bandTop(45.0), true);

    // Cursor line
    if (this->cursorY_ >= 0)
    {
        painter.setPen(QPen(foreground, 2, Qt::SolidLine));
        painter.drawLine(0, this->cursorY_, this->width(), this->cursorY_);
    }
}

void TimeoutPickerPopup::mouseMoveEvent(QMouseEvent *event)
{
    // Mirror BTTV's bounds check: moving out of the picker to any side
    // (including left/right) cancels. The popup holds a mouse grab, so
    // these positions still arrive here.
    if (!this->rect().contains(event->pos()))
    {
        this->cursorY_ = -1;
        this->state_ = timeoutPickerStateAt(-1.0, this->deleteAvailable_);
        this->update();
        return;
    }

    this->cursorY_ = event->pos().y();
    this->state_ = this->stateAt(event->pos());
    this->update();
}

void TimeoutPickerPopup::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton ||
        !this->rect().contains(event->pos()))
    {
        // Right-click (or a click outside the picker) cancels, like in BTTV
        this->close();
        return;
    }

    const auto state = this->stateAt(event->pos());
    const bool shiftHeld = event->modifiers().testFlag(Qt::ShiftModifier);
    this->close();
    Q_EMIT this->actionSelected(state.action, state.seconds, shiftHeld);
}

void TimeoutPickerPopup::leaveEvent(QEvent * /*event*/)
{
    this->cursorY_ = -1;
    this->state_ = timeoutPickerStateAt(-1.0, this->deleteAvailable_);
    this->update();
}

void TimeoutPickerPopup::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape)
    {
        this->close();
        return;
    }

    QWidget::keyPressEvent(event);
}

}  // namespace chatterino
