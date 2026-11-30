// SPDX-FileCopyrightText: 2018 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "widgets/settingspages/ModerationPage.hpp"

#include "Application.hpp"
#include "controllers/logging/ChannelLoggingModel.hpp"
#include "controllers/moderation/TimeoutBanReasonModel.hpp"
#include "controllers/moderationactions/ModerationAction.hpp"
#include "controllers/moderationactions/ModerationActionModel.hpp"
#include "singletons/Logging.hpp"
#include "singletons/Paths.hpp"
#include "singletons/Settings.hpp"
#include "util/Helpers.hpp"
#include "util/LayoutCreator.hpp"
#include "util/LoadPixmap.hpp"
#include "util/PostToThread.hpp"
#include "widgets/helper/EditableModelView.hpp"
#include "widgets/helper/IconDelegate.hpp"
#include "widgets/settingspages/SettingWidget.hpp"

#include <QComboBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QTableView>
#include <QtConcurrent/QtConcurrent>

namespace chatterino {

qint64 dirSize(QString &dirPath)
{
    QDirIterator it(dirPath, QDirIterator::Subdirectories);
    qint64 size = 0;

    while (it.hasNext())
    {
        size += it.fileInfo().size();
        it.next();
    }

    return size;
}

QString formatSize(qint64 size)
{
    QStringList units = {"Bytes", "KB", "MB", "GB", "TB", "PB"};
    int i;
    double outputSize = size;
    for (i = 0; i < units.size() - 1; i++)
    {
        if (outputSize < 1024)
        {
            break;
        }
        outputSize = outputSize / 1024;
    }
    return QString("%0 %1").arg(outputSize, 0, 'f', 2).arg(units[i]);
}

QString fetchLogDirectorySize()
{
    QString logsDirectoryPath = getSettings()->logPath.getValue().isEmpty()
                                    ? getApp()->getPaths().messageLogDirectory
                                    : getSettings()->logPath;

    auto logsSize = dirSize(logsDirectoryPath);

    return QString("Your logs currently take up %1 of space")
        .arg(formatSize(logsSize));
}

ModerationPage::ModerationPage()
{
    LayoutCreator<ModerationPage> layoutCreator(this);

    auto tabs = layoutCreator.emplace<QTabWidget>();
    this->tabWidget_ = tabs.getElement();

    auto logs = tabs.appendTab(new QVBoxLayout, "Logs");
    {
        QCheckBox *enableLogging = this->createCheckBox(
            "Enable logging", getSettings()->enableLogging);
        logs.append(enableLogging);

        auto logsPathLabel = logs.emplace<QLabel>();

        QString logExplanation =
            "<span style=\"color:#bbb\"> They are saved as plain "
            "text files per channel, containing the messages with "
            "timestamps.</span>";

        // Logs (copied from LoggingMananger)
        getSettings()->logPath.connect(
            [logsPathLabel, logExplanation](const QString &logPath,
                                            auto) mutable {
                QString pathOriginal =
                    logPath.isEmpty() ? getApp()->getPaths().messageLogDirectory
                                      : logPath;

                QString pathShortened =
                    "Logs are saved at <a href=\"file:///" + pathOriginal +
                    R"("><span style="color: white;">)" +
                    shortenString(pathOriginal, 50) + ".</span></a>";

                logsPathLabel->setText(pathShortened + logExplanation);
                logsPathLabel->setToolTip(pathOriginal);
                logsPathLabel->setWordWrap(true);
            });

        logsPathLabel->setTextFormat(Qt::RichText);
        logsPathLabel->setTextInteractionFlags(Qt::TextBrowserInteraction |
                                               Qt::LinksAccessibleByKeyboard);
        logsPathLabel->setOpenExternalLinks(true);

        auto buttons = logs.emplace<QHBoxLayout>().withoutMargin();

        // Select and Reset
        auto selectDir = buttons.emplace<QPushButton>("Select log directory ");
        auto resetDir = buttons.emplace<QPushButton>("Reset");

        getSettings()->logPath.connect(
            [element = resetDir.getElement()](const QString &path) {
                element->setEnabled(!path.isEmpty());
            });

        buttons->addStretch();

        // Show how big (size-wise) the logs are
        auto logsPathSizeLabel = logs.emplace<QLabel>();
        logsPathSizeLabel->setText(QtConcurrent::run([] {
                                       return fetchLogDirectorySize();
                                   }).result());

        // Select event
        QObject::connect(
            selectDir.getElement(), &QPushButton::clicked, this,
            [this, logsPathSizeLabel]() mutable {
                auto dirName = QFileDialog::getExistingDirectory(this);

                getSettings()->logPath = dirName;

                // Refresh: Show how big (size-wise) the logs are
                logsPathSizeLabel->setText(QtConcurrent::run([] {
                                               return fetchLogDirectorySize();
                                           }).result());
            });

        buttons->addSpacing(16);

        // Reset custom logpath
        QObject::connect(
            resetDir.getElement(), &QPushButton::clicked, this,
            [logsPathSizeLabel]() mutable {
                getSettings()->logPath = "";

                // Refresh: Show how big (size-wise) the logs are
                logsPathSizeLabel->setText(QtConcurrent::run([] {
                                               return fetchLogDirectorySize();
                                           }).result());
            });

        auto logsTimestampFormatLayout =
            logs.emplace<QHBoxLayout>().withoutMargin();
        auto logsTimestampFormatLabel =
            logsTimestampFormatLayout.emplace<QLabel>();
        logsTimestampFormatLabel->setText(
            QString("Log file timestamp format: "));

        QComboBox *logTimestampFormat = this->createComboBox(
            {"Disable", "h:mm", "hh:mm", "h:mm a", "hh:mm a", "h:mm:ss",
             "hh:mm:ss", "h:mm:ss a", "hh:mm:ss a", "h:mm:ss.zzz",
             "h:mm:ss.zzz a", "hh:mm:ss.zzz", "hh:mm:ss.zzz a"},
            getSettings()->logTimestampFormat);
        logTimestampFormat->setToolTip("a = am/pm, zzz = milliseconds");
        logsTimestampFormatLayout.append(logTimestampFormat);

        SettingWidget::checkbox("Use Twitch's timestamps",
                                getSettings()->tryUseTwitchTimestamps)
            ->setTooltip(
                "Try to use Twitch's timestamp (the time when the message was "
                "received by Twitch's chat server), rather than your "
                "computer's local timestamp.\nNote that using this setting can "
                "result in out-of-order timestamps in the log files, and that "
                "if Twitch's timestamp was unavailable for a message, it will "
                "fall back to your computer's local timestamp.")
            ->conditionallyEnabledBy(getSettings()->enableLogging)
            ->addToLayout(logs->layout());

        QCheckBox *onlyLogListedChannels =
            this->createCheckBox("Only log channels listed below",
                                 getSettings()->onlyLogListedChannels);

        onlyLogListedChannels->setEnabled(getSettings()->enableLogging);
        logs.append(onlyLogListedChannels);

        auto *separatelyStoreStreamLogs =
            this->createCheckBox("Store live stream logs as separate files",
                                 getSettings()->separatelyStoreStreamLogs);

        separatelyStoreStreamLogs->setEnabled(getSettings()->enableLogging);
        logs.append(separatelyStoreStreamLogs);

        // Select event
        QObject::connect(
            enableLogging, &QCheckBox::stateChanged, this,
            [enableLogging, onlyLogListedChannels,
             separatelyStoreStreamLogs]() mutable {
                onlyLogListedChannels->setEnabled(enableLogging->isChecked());
                separatelyStoreStreamLogs->setEnabled(
                    getSettings()->enableLogging);
            });

        EditableModelView *view =
            logs.emplace<EditableModelView>(
                    (new ChannelLoggingModel(nullptr))
                        ->initialized(&getSettings()->loggedChannels))
                .getElement();

        view->setTitles({"Twitch channels"});
        view->getTableView()->horizontalHeader()->setSectionResizeMode(
            QHeaderView::Fixed);
        view->getTableView()->horizontalHeader()->setSectionResizeMode(
            0, QHeaderView::Stretch);

        // We can safely ignore this signal connection since we own the view
        std::ignore = view->addButtonPressed.connect([] {
            getSettings()->loggedChannels.append(ChannelLog("channel"));
        });

    }  // logs end

    auto modMode = tabs.appendTab(new QVBoxLayout, "Moderation buttons");
    {
        // clang-format off
        auto label = modMode.emplace<QLabel>(
            "Moderation mode is enabled by clicking <img width='18' height='18' src=':/buttons/moderationDisabledDarkMode18x18.png'> in a channel that you moderate.<br><br>"
            "Moderation buttons can be bound to chat commands such as \"/ban {user.name}\", \"/timeout {user.name} 1000\", \"/w someusername !report {user.name} was bad in channel {channel.name}\" or any other custom text commands.<br>"
            "For deleting messages use /delete {msg.id}.<br><br>"
            "More information can be found <a href='https://wiki.chatterino.com/Moderation/#moderation-mode'>here</a>.");
        label->setOpenExternalLinks(true);
        label->setWordWrap(true);
        label->setStyleSheet("color: #bbb");
        // clang-format on

        //        auto form = modMode.emplace<QFormLayout>();
        //        {
        //            form->addRow("Action on timed out messages
        //            (unimplemented):",
        //                         this->createComboBox({"Disable", "Hide"},
        //                         getSettings()->timeoutAction));
        //        }

        EditableModelView *view =
            modMode
                .emplace<EditableModelView>(
                    (new ModerationActionModel(nullptr))
                        ->initialized(&getSettings()->moderationActions))
                .getElement();

        view->setTitles({"Action", "Icon"});
        view->getTableView()->horizontalHeader()->setSectionResizeMode(
            QHeaderView::Fixed);
        view->getTableView()->horizontalHeader()->setSectionResizeMode(
            0, QHeaderView::Stretch);
        view->getTableView()->setItemDelegateForColumn(
            ModerationActionModel::Column::Icon, new IconDelegate(view));
        QObject::connect(
            view->getTableView(), &QTableView::clicked,
            [this, view](const QModelIndex &clicked) {
                if (clicked.column() == ModerationActionModel::Column::Icon)
                {
                    auto fileUrl = QFileDialog::getOpenFileUrl(
                        this, "Open Image", QUrl(),
                        "Image Files (*.png *.jpg *.jpeg)");
                    view->getModel()->setData(clicked, fileUrl, Qt::UserRole);
                    view->getModel()->setData(clicked, fileUrl.fileName(),
                                              Qt::DisplayRole);
                    // Clear the icon if the user canceled the dialog
                    if (fileUrl.isEmpty())
                    {
                        view->getModel()->setData(clicked, QVariant(),
                                                  Qt::DecorationRole);
                    }
                    else
                    {
                        // QPointer will be cleared when view is destroyed
                        QPointer<EditableModelView> viewtemp = view;

                        loadPixmapFromUrl(
                            {fileUrl.toString()},
                            [clicked, view = viewtemp](const QPixmap &pixmap) {
                                postToThread([clicked, view, pixmap]() {
                                    if (view.isNull())
                                    {
                                        return;
                                    }

                                    view->getModel()->setData(
                                        clicked, pixmap, Qt::DecorationRole);
                                });
                            });
                    }
                }
            });

        // We can safely ignore this signal connection since we own the view
        std::ignore = view->addButtonPressed.connect([] {
            getSettings()->moderationActions.append(
                ModerationAction("/timeout {user.name} 300"));
        });

        SettingWidget::checkbox("Custom timeout picker on username right-click",
                                getSettings()->moderationTimeoutPicker)
            ->setTooltip(
                "When you are a moderator of a channel, right-clicking a "
                "username opens a picker where the position decides the "
                "action: the closer to the top, the longer the timeout - the "
                "very top bans, below the middle purges and the bottom "
                "deletes the clicked message. Shift+click asks for a reason.\n"
                "This replaces the regular username right-click behavior.\n"
                "(Ported from the BetterTTV browser extension)")
            ->addToLayout(modMode->layout());
    }

    auto repeated = tabs.appendTab(new QVBoxLayout, "Repeated messages");
    {
        auto &s = *getSettings();
        auto note = repeated.emplace<QLabel>(
            "Moderator tool for spotting spam, ported from Chatty. Similar "
            "messages from the same user are marked (xN). The line stays "
            "visible, and the count is not written into the logged text. This "
            "runs whenever it is enabled. Unique chat (R9K), under Advanced, "
            "hides similar lines instead.");
        note->setWordWrap(true);
        note->setStyleSheet("color: #bbb");

        auto hint = repeated.emplace<QLabel>(
            "To color or alert on a repeat count, add a Filter highlight under "
            "Highlights (Add -> Filter highlight) with an expression such as "
            "\"message.repeat_count >= 10\". The variable is also available in "
            "the split filters.");
        hint->setWordWrap(true);
        hint->setStyleSheet("color: #bbb");

        SettingWidget::checkbox("Detect repeated messages", s.repeatMsgEnabled)
            ->setTooltip(
                "Counts this user's own recent messages. It does not hide "
                "chat. R9K will not hide a line that already has a repeat "
                "mark.")
            ->addToLayout(repeated->layout());
        repeated.emplace<QLabel>("Similarity method");
        auto *method = new QComboBox;
        method->addItems({"Strict - length gate and counted bigrams",
                          "Lenient - unique bigrams, repeats of the same "
                          "letters count less"});
        method->setCurrentIndex(s.repeatMsgMethod.getValue() == 2 ? 1 : 0);
        QObject::connect(
            method, QOverload<int>::of(&QComboBox::currentIndexChanged),
            [](int index) {
                if (index >= 0)
                {
                    getSettings()->repeatMsgMethod = index == 1 ? 2 : 1;
                }
            });
        repeated.append(method);
        SettingWidget::intInput("Similarity threshold", s.repeatMsgSimilarity,
                                {.min = 1, .max = 100, .suffix = "%"})
            ->setTooltip(
                "How similar a later message must be, from 1 to 100, before "
                "it counts toward the threshold.")
            ->addToLayout(repeated->layout());
        SettingWidget::intInput("Repetitions threshold", s.repeatMsgRepetitions,
                                {.min = 2, .max = 50})
            ->setTooltip(
                "How many similar messages from that user are required "
                "before the line is marked (xN). The first one is 1.")
            ->addToLayout(repeated->layout());
        SettingWidget::intInput("Minimum message length", s.repeatMsgMinLength,
                                {.min = 0, .max = 500})
            ->setTooltip(
                "Messages shorter than this are not compared. Length is the "
                "raw message, before ignored characters are removed.")
            ->addToLayout(repeated->layout());
        SettingWidget::checkbox(
            "Don't count emotes towards the minimum message length",
            s.repeatMsgIgnoreEmotes)
            ->setTooltip(
                "Twitch, BetterTTV, FrankerFaceZ and 7TV emotes are left out "
                "when the minimum message length is checked, so a message "
                "that is mostly emotes counts as short. Emotes are only "
                "recognized when they are written exactly as named (case "
                "sensitive) and the sender has access to them: Twitch "
                "emotes come from the message tags, and BTTV/FFZ/7TV emotes "
                "from the channel and global sets. Subscriber emotes of "
                "other channels are not recognized, so their text counts "
                "like normal text.")
            ->addToLayout(repeated->layout());
        SettingWidget::intInput("Check messages this far back (seconds)",
                                s.repeatMsgWindowSeconds,
                                {.min = 1, .max = 86400, .suffix = "s"})
            ->setTooltip(
                "Only messages newer than this many seconds are compared.")
            ->addToLayout(repeated->layout());
        SettingWidget::lineEdit("Ignored characters", s.repeatMsgIgnoredChars,
                                "")
            ->setTooltip("These characters are removed before two messages are "
                         "compared. They still appear in chat.")
            ->addToLayout(repeated->layout());
        SettingWidget::checkbox("Do not check moderators",
                                s.repeatMsgIgnoreMods)
            ->setTooltip(
                "Skip messages sent by other moderators. Your own messages "
                "are skipped too while you have the moderator badge. "
                "Broadcasters are still checked.")
            ->addToLayout(repeated->layout());
        SettingWidget::checkbox("Do not check VIPs", s.repeatMsgIgnoreVips)
            ->setTooltip(
                "Skip messages from users who have the VIP badge in this "
                "channel.")
            ->addToLayout(repeated->layout());
        repeated->addStretch(1);
    }

    auto reasons = tabs.appendTab(new QVBoxLayout, "Timeout/Ban Reasons");
    {
        auto note = reasons.emplace<QLabel>(
            "When enabled, timeouts and bans that are sent without a reason "
            "get one from this list. A reason you type yourself, or pick "
            "through the timeout picker or moderation buttons, is left "
            "untouched. Each entry can be used for timeouts, bans, or both; "
            "empty entries and entries with neither box checked are ignored. "
            "In-order selection follows the table from top to bottom.");
        note->setWordWrap(true);
        note->setStyleSheet("color: #bbb");

        auto *enabled = this->createCheckBox(
            "Use automatic reasons for timeouts and bans without a reason",
            getSettings()->autoTimeoutBanReasonsEnabled);
        reasons.append(enabled);

        auto modeRow = reasons.emplace<QHBoxLayout>().withoutMargin();
        modeRow->addWidget(new QLabel("Selection"));
        auto *mode = new QComboBox;
        mode->addItems({"In order (top to bottom)", "Random"});
        mode->setCurrentIndex(
            getSettings()->autoTimeoutBanReasonsRandom.getValue() ? 1 : 0);
        QObject::connect(
            mode, QOverload<int>::of(&QComboBox::currentIndexChanged),
            [](int index) {
                if (index >= 0)
                {
                    getSettings()->autoTimeoutBanReasonsRandom = index == 1;
                }
            });
        modeRow->addWidget(mode);
        modeRow->addStretch(1);

        auto *view =
            reasons
                .emplace<EditableModelView>(
                    (new TimeoutBanReasonModel(nullptr))
                        ->initialized(&getSettings()->timeoutBanReasons))
                .getElement();
        view->setTitles({"Reason", "Timeout", "Ban"});
        auto *header = view->getTableView()->horizontalHeader();
        header->setSectionResizeMode(TimeoutBanReasonModel::Column::Reason,
                                     QHeaderView::Stretch);
        header->setSectionResizeMode(TimeoutBanReasonModel::Column::Timeout,
                                     QHeaderView::ResizeToContents);
        header->setSectionResizeMode(TimeoutBanReasonModel::Column::Ban,
                                     QHeaderView::ResizeToContents);

        // We can safely ignore this signal connection since we own the view
        std::ignore = view->addButtonPressed.connect([] {
            getSettings()->timeoutBanReasons.append(
                TimeoutBanReason{QString(), true, true});
        });
    }

    this->addModerationButtonSettings(tabs.getElement());

    // ---- misc
    this->itemsChangedTimer_.setSingleShot(true);
}

void ModerationPage::addModerationButtonSettings(QTabWidget *tabs)
{
    auto timeoutLayout =
        LayoutCreator{tabs}.appendTab(new QVBoxLayout, "User Timeout Buttons");
    auto texts = timeoutLayout.emplace<QVBoxLayout>().withoutMargin();
    {
        auto infoLabel = texts.emplace<QLabel>();
        infoLabel->setText(
            "Customize the timeout buttons in the user popup (accessible "
            "through clicking a username).\nUse seconds (s), "
            "minutes (m), hours (h), days (d) or weeks (w).");

        infoLabel->setAlignment(Qt::AlignCenter);

        auto maxLabel = texts.emplace<QLabel>();
        maxLabel->setText("(maximum timeout duration = 2 w)");
        maxLabel->setAlignment(Qt::AlignCenter);
    }
    texts->setContentsMargins(0, 0, 0, 15);
    texts->setSizeConstraint(QLayout::SetMaximumSize);

    const auto valueChanged = [=, this] {
        const auto index = QObject::sender()->objectName().toInt();

        auto *const line = this->durationInputs_[index];
        const auto duration = line->text().toInt();
        const auto unit = this->unitInputs_[index]->currentText();

        // safety mechanism for setting days and weeks
        if (unit == "d" && duration > 14)
        {
            line->setText("14");
            return;
        }
        else if (unit == "w" && duration > 2)
        {
            line->setText("2");
            return;
        }

        auto timeouts = getSettings()->timeoutButtons.getValue();
        timeouts[index] = TimeoutButton{unit, duration};
        getSettings()->timeoutButtons.setValue(timeouts);
    };

    // build one line for each customizable button
    auto i = 0;
    for (const auto &tButton : getSettings()->timeoutButtons.getValue())
    {
        const auto buttonNumber = QString::number(i);
        auto timeout = timeoutLayout.emplace<QHBoxLayout>().withoutMargin();

        auto buttonLabel = timeout.emplace<QLabel>();
        buttonLabel->setText(QString("Button %1: ").arg(++i));

        auto *lineEditDurationInput = new QLineEdit();
        lineEditDurationInput->setObjectName(buttonNumber);
        lineEditDurationInput->setValidator(new QIntValidator(1, 99, this));
        lineEditDurationInput->setText(QString::number(tButton.second));
        lineEditDurationInput->setAlignment(Qt::AlignRight);
        lineEditDurationInput->setMaximumWidth(30);
        timeout.append(lineEditDurationInput);

        auto *timeoutDurationUnit = new QComboBox();
        timeoutDurationUnit->setObjectName(buttonNumber);
        timeoutDurationUnit->addItems({"s", "m", "h", "d", "w"});
        timeoutDurationUnit->setCurrentText(tButton.first);
        timeout.append(timeoutDurationUnit);

        QObject::connect(lineEditDurationInput, &QLineEdit::textChanged, this,
                         valueChanged);

        QObject::connect(timeoutDurationUnit, &QComboBox::currentTextChanged,
                         this, valueChanged);

        timeout->addStretch();

        this->durationInputs_.push_back(lineEditDurationInput);
        this->unitInputs_.push_back(timeoutDurationUnit);

        timeout->setContentsMargins(40, 0, 0, 0);
        timeout->setSizeConstraint(QLayout::SetMaximumSize);
    }
    timeoutLayout->addStretch();
}

void ModerationPage::selectModerationActions()
{
    this->tabWidget_->setCurrentIndex(1);
}

}  // namespace chatterino
