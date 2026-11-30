// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/moderation/TimeoutBanReasonModel.hpp"

#include "util/StandardItemHelper.hpp"

namespace chatterino {

TimeoutBanReasonModel::TimeoutBanReasonModel(QObject *parent)
    : SignalVectorModel<TimeoutBanReason>(3, parent)
{
}

TimeoutBanReason TimeoutBanReasonModel::getItemFromRow(
    std::vector<QStandardItem *> &row, const TimeoutBanReason &original,
    std::optional<QModelIndex> index, std::optional<int> role)
{
    (void)original;
    (void)index;
    (void)role;

    return {
        .text = row[Column::Reason]->data(Qt::EditRole).toString(),
        .timeout = row[Column::Timeout]->checkState() == Qt::Checked,
        .ban = row[Column::Ban]->checkState() == Qt::Checked,
    };
}

void TimeoutBanReasonModel::getRowFromItem(const TimeoutBanReason &item,
                                           std::vector<QStandardItem *> &row)
{
    setStringItem(row[Column::Reason], item.text);
    setBoolItem(row[Column::Timeout], item.timeout);
    setBoolItem(row[Column::Ban], item.ban);
}

}  // namespace chatterino
