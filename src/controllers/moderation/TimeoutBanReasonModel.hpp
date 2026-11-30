// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include "common/SignalVectorModel.hpp"
#include "controllers/moderation/TimeoutBanReason.hpp"

#include <QObject>

#include <optional>
#include <vector>

namespace chatterino {

class TimeoutBanReasonModel : public SignalVectorModel<TimeoutBanReason>
{
public:
    explicit TimeoutBanReasonModel(QObject *parent);

    enum Column {
        Reason = 0,
        Timeout = 1,
        Ban = 2,
    };

protected:
    TimeoutBanReason getItemFromRow(std::vector<QStandardItem *> &row,
                                    const TimeoutBanReason &original,
                                    std::optional<QModelIndex> index,
                                    std::optional<int> role) override;

    void getRowFromItem(const TimeoutBanReason &item,
                        std::vector<QStandardItem *> &row) override;
};

}  // namespace chatterino
