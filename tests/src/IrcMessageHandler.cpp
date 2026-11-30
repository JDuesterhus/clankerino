// SPDX-FileCopyrightText: 2022 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "providers/twitch/IrcMessageHandler.hpp"

#include "common/Env.hpp"
#include "common/Literals.hpp"
#include "controllers/accounts/AccountController.hpp"
#include "controllers/highlights/HighlightController.hpp"
#include "controllers/highlights/types/AnyHighlight.hpp"
#include "controllers/ignores/IgnorePhrase.hpp"
#include "controllers/sound/NullBackend.hpp"
#include "lib/Snapshot.hpp"
#include "messages/Emote.hpp"
#include "messages/Message.hpp"
#include "mocks/BaseApplication.hpp"
#include "mocks/ChatterinoBadges.hpp"
#include "mocks/DisabledStreamerMode.hpp"
#include "mocks/EmoteController.hpp"
#include "mocks/Helix.hpp"
#include "mocks/LinkResolver.hpp"
#include "mocks/Logging.hpp"
#include "mocks/TwitchIrcServer.hpp"
#include "mocks/UserData.hpp"
#include "providers/bttv/BttvBadges.hpp"
#include "providers/ffz/FfzBadges.hpp"
#include "providers/seventv/SeventvBadges.hpp"
#include "providers/twitch/api/Helix.hpp"
#include "providers/twitch/ChannelPointReward.hpp"
#include "providers/twitch/TwitchAccount.hpp"
#include "providers/twitch/TwitchBadge.hpp"
#include "providers/twitch/TwitchBadges.hpp"
#include "providers/twitch/TwitchChannel.hpp"
#include "Test.hpp"
#include "util/IrcHelpers.hpp"
#include "util/VectorMessageSink.hpp"

#include <IrcConnection>
#include <QColor>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringBuilder>
#include <QtCore/qtestsupport_core.h>

#include <unordered_map>
#include <vector>

using namespace chatterino;
using namespace literals;

namespace {

/// Controls whether snapshots will be updated (true) or verified (false)
///
/// In CI, all snapshots must be verified, thus the integrity tests checks for
/// this constant.
///
/// When adding a test, start with `{ "input": "..." }` and set this to `true`
/// to generate an initial snapshot. Make sure to verify the output!
const bool UPDATE_SNAPSHOTS =
    chatterino::env::readBool("CHATTERINO_UPDATE_TEST_SNAPSHOTS", false);

const QString IRC_CATEGORY = u"IrcMessageHandler"_s;

class MockApplication : public mock::BaseApplication
{
public:
    MockApplication(const QString &settingsData)
        : mock::BaseApplication(settingsData, /*runMigrations*/ true)
        , highlights(this->settings, &this->accounts)
    {
    }

    EmoteController *getEmotes() override
    {
        return &this->emotes;
    }

    IUserDataController *getUserData() override
    {
        return &this->userData;
    }

    AccountController *getAccounts() override
    {
        return &this->accounts;
    }

    ITwitchIrcServer *getTwitch() override
    {
        return &this->twitch;
    }

    IChatterinoBadges *getChatterinoBadges() override
    {
        return &this->chatterinoBadges;
    }

    FfzBadges *getFfzBadges() override
    {
        return &this->ffzBadges;
    }

    BttvBadges *getBttvBadges() override
    {
        return &this->bttvBadges;
    }

    SeventvBadges *getSeventvBadges() override
    {
        return &this->seventvBadges;
    }

    HighlightController *getHighlights() override
    {
        return &this->highlights;
    }

    BttvEmotes *getBttvEmotes() override
    {
        return &this->bttvEmotes;
    }

    FfzEmotes *getFfzEmotes() override
    {
        return &this->ffzEmotes;
    }

    SeventvEmotes *getSeventvEmotes() override
    {
        return &this->seventvEmotes;
    }

    ILogging *getChatLogger() override
    {
        return &this->logging;
    }

    TwitchBadges *getTwitchBadges() override
    {
        return &this->twitchBadges;
    }

    ILinkResolver *getLinkResolver() override
    {
        return &this->linkResolver;
    }

    ISoundController *getSound() override
    {
        return &this->sound;
    }

    mock::EmptyLogging logging;
    AccountController accounts;
    mock::EmoteController emotes;
    mock::Helix helix;
    mock::UserDataController userData;
    mock::MockTwitchIrcServer twitch;
    mock::ChatterinoBadges chatterinoBadges;
    FfzBadges ffzBadges;
    BttvBadges bttvBadges;
    SeventvBadges seventvBadges;
    HighlightController highlights;
    BttvEmotes bttvEmotes;
    FfzEmotes ffzEmotes;
    SeventvEmotes seventvEmotes;
    TwitchBadges twitchBadges;
    mock::EmptyLinkResolver linkResolver;
    NullBackend sound;
};

std::pair<const EmoteName, EmotePtr> makeEmote(Emote &&emote)
{
    auto ptr = std::make_shared<Emote>(std::move(emote));
    ptr->homePage = {u"https://chatterino.com/" % ptr->name.string};
    ptr->tooltip = {ptr->name.string % u" Tooltip"_s};
    ptr->author = {u"Chatterino"_s};
    ptr->images = {
        Url{u"https://chatterino.com/" % ptr->name.string % u".png"}};
    return {ptr->name, ptr};
}

using EmoteMapPtr = std::shared_ptr<const EmoteMap>;

EmoteMapPtr makeEmotes(auto &&...emotes)
{
    auto map = std::make_shared<EmoteMap>();
    ((map->emplace(makeEmote(std::forward<decltype(emotes)>(emotes)))), ...);
    return map;
}

QT_WARNING_PUSH
QT_WARNING_DISABLE_CLANG("-Wmissing-field-initializers")

struct MockEmotes {
    EmoteMapPtr seventv;
    EmoteMapPtr bttv;
    EmoteMapPtr ffz;
    EmoteMapPtr twitchAccount;

    static MockEmotes channel()
    {
        return {
            .seventv = makeEmotes(
                Emote{
                    .name = {u"7TVEmote"_s},
                    .id = {u"1"_s},
                },
                Emote{
                    .name = {u"7TVEmote0w"_s},
                    .zeroWidth = true,
                    .id = {u"2"_s},
                    .baseName = EmoteName{u"ZeroWidth"_s},
                },
                Emote{
                    .name = {u"PogChamp"_s},
                    .id = {u"3"_s},
                }),
            .bttv = makeEmotes(
                Emote{
                    .name = {u"BTTVEmote"_s},
                },
                Emote{
                    .name = {u"Kappa"_s},
                }),
            .ffz = makeEmotes(
                Emote{
                    .name = {u"FFZEmote"_s},
                },
                Emote{
                    .name = {u"Keepo"_s},
                }),
        };
    }

    static MockEmotes twitchdev()
    {
        return {
            .seventv = makeEmotes(Emote{
                .name = {u"7TVTwitchDev"_s},
                .id = {u"t5"_s},
            }),
            .bttv = makeEmotes(Emote{
                .name = {u"BTTVTwitchDev"_s},
            }),
            .ffz = makeEmotes(Emote{
                .name = {u"FFZTwitchDev"_s},
            }),
        };
    }

    static MockEmotes global()
    {
        return {
            .seventv = makeEmotes(Emote{
                .name = {u"7TVGlobal"_s},
                .id = {u"G1"_s},
            }),
            .bttv = makeEmotes(Emote{
                .name = {u"BTTVGlobal"_s},
            }),
            .ffz = makeEmotes(Emote{
                .name = {u"FFZGlobal"_s},
            }),
            .twitchAccount = makeEmotes(Emote{
                .name = {u"MyCoolTwitchEmote"_s},
                .id = {u"5678"_s},
            }),
        };
    }
};

const QByteArray CHEERMOTE_JSON{R"({
    "prefix": "Cheer",
    "tiers": [
    {
        "min_bits": 1,
        "id": "1",
        "color": "#979797",
        "images": {
            "dark": {
                "animated": {
                    "1": "https://chatterino.com/bits/1.gif",
                    "2": "https://chatterino.com/bits/2.gif",
                    "4": "https://chatterino.com/bits/4.gif"
                },
                "static": {
                    "1": "https://chatterino.com/bits/1.png",
                    "2": "https://chatterino.com/bits/2.png",
                    "4": "https://chatterino.com/bits/4.png"
                }
            }
        },
        "can_cheer": true,
        "show_in_bits_card": true
    },
    {
        "min_bits": 100,
        "id": "100",
        "color": "#9c3ee8",
        "images": {
            "dark": {
                "animated": {
                    "1": "https://chatterino.com/bits/1.gif",
                    "2": "https://chatterino.com/bits/2.gif",
                    "4": "https://chatterino.com/bits/4.gif"
                },
                "static": {
                    "1": "https://chatterino.com/bits/1.png",
                    "2": "https://chatterino.com/bits/2.png",
                    "4": "https://chatterino.com/bits/4.png"
                }
            }
        },
        "can_cheer": true,
        "show_in_bits_card": true
    }
    ],
    "type": "global_first_party",
    "order": 1,
    "last_updated": "2018-05-22T00:06:04Z",
    "is_charitable": false
})"_ba};

const QByteArray LOCAL_BADGE_JSON{R"({
    "data": [
        {
            "set_id": "subscriber",
            "versions": [
                {
                "click_url": null,
                "description": "Subscriber",
                "id": "3072",
                "image_url_1x": "https://chatterino.com/tb-1",
                "image_url_2x": "https://chatterino.com/tb-2",
                "image_url_4x": "https://chatterino.com/tb-3",
                "title": "Subscriber"
                }
            ]
        }
    ]
})"_ba};

const QByteArray SETTINGS_DEFAULT{"{}"_ba};

std::shared_ptr<TwitchChannel> makeMockTwitchChannel(
    const QString &name, const testlib::Snapshot &snapshot)
{
    auto chan = std::make_shared<TwitchChannel>(name);
    auto mocks = MockEmotes::channel();
    chan->setSeventvEmotes(std::move(mocks.seventv));
    chan->setBttvEmotes(std::move(mocks.bttv));
    chan->setFfzEmotes(std::move(mocks.ffz));

    QJsonObject defaultImage{
        {u"url_1x"_s, u"https://chatterino.com/reward1x.png"_s},
        {u"url_2x"_s, u"https://chatterino.com/reward2x.png"_s},
        {u"url_4x"_s, u"https://chatterino.com/reward4x.png"_s},
    };
    chan->addKnownChannelPointReward({{
        {u"channel_id"_s, u"11148817"_s},
        {u"id"_s, u"unused"_s},
        {u"reward"_s,
         {{
             {u"channel_id"_s, u"11148817"_s},
             {u"cost"_s, 1},
             {u"id"_s, u"31a2344e-0fce-4229-9453-fb2e8b6dd02c"_s},
             {u"is_user_input_required"_s, true},
             {u"title"_s, u"my reward"_s},
             {u"image"_s, defaultImage},
         }}},
    }});
    chan->addKnownChannelPointReward({{
        {u"channel_id"_s, u"11148817"_s},
        {u"id"_s, u"unused"_s},
        {u"reward"_s,
         {{
             {u"channel_id"_s, u"11148817"_s},
             {u"cost"_s, 1},
             {u"id"_s, u"dc8d1dac-256e-42b9-b7ba-40b32e5294e2"_s},
             {u"is_user_input_required"_s, false},
             {u"title"_s, u"test"_s},
             {u"image"_s, defaultImage},
         }}},
    }});
    chan->addKnownChannelPointReward({{
        {u"channel_id"_s, u"11148817"_s},
        {u"id"_s, u"unused"_s},
        {u"reward"_s,
         {{
             {u"channel_id"_s, u"11148817"_s},
             {u"cost"_s, 1},
             {u"default_bits_cost"_s, 2},
             {u"bits_cost"_s, 0},
             {u"pricing_type"_s, u"BITS"_s},
             {u"reward_type"_s, u"CELEBRATION"_s},
             {u"is_user_input_required"_s, false},
             {u"title"_s, u"BitReward"_s},
             {u"image"_s, defaultImage},
         }}},
        {u"redemption_metadata"_s,
         QJsonObject{
             {u"celebration_emote_metadata"_s,
              QJsonObject{
                  {u"emote"_s,
                   {{
                       {u"id"_s, u"42"_s},
                       {u"token"_s, u"MyBitsEmote"_s},
                   }}},
              }},
         }},
    }});

    chan->setUserColor("UserColor", {1, 2, 3, 4});
    chan->setUserColor("UserColor2", {5, 6, 7, 8});
    chan->addRecentChatter("UserChatter");
    chan->addRecentChatter("UserColor");

    chan->setCheerEmoteSets({
        HelixCheermoteSet{QJsonDocument::fromJson(CHEERMOTE_JSON).object()},
    });

    chan->setFfzChannelBadges({{u"123456"_s, {3, 4}}});

    chan->addTwitchBadgeSets(HelixChannelBadges{
        QJsonDocument::fromJson(LOCAL_BADGE_JSON).object(),
    });

    if (snapshot.param("ffzCustomVipBadge").toBool())
    {
        chan->setFfzCustomVipBadge(std::make_shared<Emote>(Emote{
            .name = {},
            .images = {Url{"https://chatterino.com/ffz-vip1x.png"}},
            .tooltip = {"VIP"},
            .homePage = {},
        }));
    }
    if (snapshot.param("ffzCustomModBadge").toBool())
    {
        chan->setFfzCustomModBadge(std::make_shared<Emote>(Emote{
            .name = {},
            .images = {Url{"https://chatterino.com/ffz-mod1x.png"}},
            .tooltip = {"Moderator"},
            .homePage = {},
        }));
    }

    return chan;
}

QT_WARNING_POP

}  // namespace

class TestIrcMessageHandlerP : public ::testing::TestWithParam<QString>
{
public:
    void SetUp() override
    {
        auto param = TestIrcMessageHandlerP::GetParam();
        this->snapshot = testlib::Snapshot::read(IRC_CATEGORY, param);

        this->mockApplication =
            std::make_unique<MockApplication>(QString::fromUtf8(
                this->snapshot->mergedSettings(SETTINGS_DEFAULT)));
        auto mocks = MockEmotes::global();
        this->mockApplication->seventvEmotes.setGlobalEmotes(mocks.seventv);
        this->mockApplication->bttvEmotes.setEmotes(mocks.bttv);
        this->mockApplication->ffzEmotes.setEmotes(mocks.ffz);
        this->mockApplication->getAccounts()->twitch.getCurrent()->setEmotes(
            mocks.twitchAccount);
        this->mockApplication->getUserData()->setUserColor(u"117691339"_s,
                                                           u"#DAA521"_s);

        this->mockApplication->getAccounts()
            ->twitch.getCurrent()
            ->blockUserLocally(u"12345"_s, u"blocked"_s);

        auto makeBadge = [](QStringView platform, QStringView name) {
            return std::make_shared<Emote>(Emote{
                .name = {platform.toString().toLower() % ':' % name},
                .images = {Url{u"https://chatterino.com/" % name % u".png"}},
                .tooltip = {name % u" badge"},
                .homePage = {},
                .zeroWidth = false,
                .id = {},
                .author = {},
                .baseName = {},
            });
        };

        // Chatterino
        this->mockApplication->chatterinoBadges.setBadge(
            {u"123456"_s}, makeBadge(u"chatterino", u"Chatterino"));

        // FrankerFaceZ
        this->mockApplication->ffzBadges.registerBadge(
            1, {.emote = makeBadge(u"frankerfacez", u"FFZ1"),
                .color = {9, 10, 11, 12}});
        this->mockApplication->ffzBadges.registerBadge(
            2, {.emote = makeBadge(u"frankerfacez", u"FFZ2"),
                .color = {13, 14, 15, 16}});
        this->mockApplication->ffzBadges.registerBadge(
            3, {.emote = makeBadge(u"frankerfacez", u"FFZ2"),
                .color = {17, 18, 19, 20}});
        this->mockApplication->ffzBadges.registerBadge(
            4, {.emote = makeBadge(u"frankerfacez", u"FFZ2"),
                .color = {21, 22, 23, 24}});
        this->mockApplication->getFfzBadges()->assignBadgeToUser({u"123456"_s},
                                                                 1);
        this->mockApplication->getFfzBadges()->assignBadgeToUser({u"123456"_s},
                                                                 2);

        // 7TV
        this->mockApplication->getSeventvBadges()->registerBadge({
            {u"id"_s, u"1"_s},
            {u"name"_s, u"7TV badge name"_s},
            {u"tooltip"_s, u"7TV badge"_s},
            {
                u"host"_s,
                {{
                    {u"url"_s, u"//chatterino.com/7tv/"_s},
                    {u"files"_s,
                     QJsonArray{
                         {{
                             {u"name"_s, u"1x"_s},
                             {u"format"_s, u"WEBP"_s},
                             {u"width"_s, 16},
                         }},
                     }},
                }},
            },
        });
        this->mockApplication->getSeventvBadges()->assignBadgeToUser(
            u"1"_s, {u"123456"_s});

        // BetterTTV
        this->mockApplication->getBttvBadges()->registerBadge({
            {u"startedAt"_s, u"2017-01-11T09:54:10.000Z"_s},
            {u"url"_s, u"https://chatterino.com/betterttv/test.png"_s},
        });
        this->mockApplication->getBttvBadges()->assignBadgeToUser(
            u"https://chatterino.com/betterttv/test.png"_s, {u"123456"_s});

        // Twitch
        this->mockApplication->getTwitchBadges()->loadLocalBadges();

        this->twitchdevChannel = std::make_shared<TwitchChannel>("twitchdev");
        this->twitchdevChannel->setRoomId("141981764");

        auto tdMocks = MockEmotes::twitchdev();
        this->twitchdevChannel->setSeventvEmotes(std::move(tdMocks.seventv));
        this->twitchdevChannel->setBttvEmotes(std::move(tdMocks.bttv));
        this->twitchdevChannel->setFfzEmotes(std::move(tdMocks.ffz));

        this->mockApplication->twitch.mockChannels.emplace(
            "twitchdev", this->twitchdevChannel);

        const auto helixExpectations =
            this->snapshot->param("helixExpectations").toObject();
        if (!helixExpectations.isEmpty())
        {
            initializeHelix(&this->mockHelix);

            int nCalls =
                helixExpectations.value("getSharedChatSession").toInt();
            if (nCalls > 0)
            {
                EXPECT_CALL(this->mockHelix, getSharedChatSession)
                    .Times(nCalls);
            }
        }
    }

    void TearDown() override
    {
        this->twitchdevChannel.reset();
        this->mockApplication.reset();
        this->snapshot.reset();
    }

    std::shared_ptr<TwitchChannel> twitchdevChannel;
    std::unique_ptr<MockApplication> mockApplication;
    std::unique_ptr<testlib::Snapshot> snapshot;
    testing::StrictMock<mock::Helix> mockHelix;
};

/// This tests the process of parsing IRC messages and emitting `MessagePtr`s.
///
/// Even though it's in the message builder category, this uses
/// `IrcMesssageHandler` to ensure the correct (or: "real") arguments to build
/// messages.
///
/// Tests are contained in `tests/snapshots/IrcMessageHandler`. Fixtures
/// consist of an object with the keys `input`, `output`, `settings` (optional),
/// and `params` (optional).
///
/// `UPDATE_SNAPSHOTS` (top) controls whether the `output` will be generated or
/// checked.
///
/// `params` is an optional object with the following keys:
/// - `prevMessages`: An array of past messages (used for replies)
/// - `findAllUsernames`: A boolean controlling the equally named setting
///   (default: false)
/// - `nAdditional`: Include n additional built messages (from `prevMessages`)
/// - `helixExpectations`: An object with names of Helix API methods that will
///   be called during the test and the expected call count. Name of the method
///   is the key and the number of calls its value.
TEST_P(TestIrcMessageHandlerP, Run)
{
    auto channel = makeMockTwitchChannel(u"pajlada"_s, *snapshot);

    VectorMessageSink sink;

    const auto &userData = snapshot->param("userData").toObject();
    for (auto it = userData.begin(); it != userData.end(); ++it)
    {
        const auto &userID = it.key();
        const auto &data = it.value().toObject();
        if (auto color = data.value("color").toString(); !color.isEmpty())
        {
            this->mockApplication->getUserData()->setUserColor(userID, color);
        }
    }

    for (auto prevInput : snapshot->param("prevMessages").toArray())
    {
        auto *ircMessage = Communi::IrcMessage::fromData(
            prevInput.toString().toUtf8(), nullptr);
        ASSERT_NE(ircMessage, nullptr);
        IrcMessageHandler::parseMessageInto(ircMessage, sink, channel.get());
        delete ircMessage;
    }

    auto *ircMessage =
        Communi::IrcMessage::fromData(snapshot->inputUtf8(), nullptr);
    ASSERT_NE(ircMessage, nullptr);

    auto nAdditionalMessages = snapshot->param("nAdditional").toInt(0);
    ASSERT_GE(sink.messages().size(), nAdditionalMessages);

    auto firstAddedMsg = sink.messages().size() - nAdditionalMessages;
    IrcMessageHandler::parseMessageInto(ircMessage, sink, channel.get());

    QJsonArray got;
    for (auto i = firstAddedMsg; i < sink.messages().size(); i++)
    {
        got.append(sink.messages()[i]->toJson());
    }

    delete ircMessage;

    ASSERT_TRUE(snapshot->run(got, UPDATE_SNAPSHOTS))
        << "Snapshot " << snapshot->name() << " failed. Expected JSON to be\n"
        << QJsonDocument(snapshot->output().toArray()).toJson() << "\nbut got\n"
        << QJsonDocument(got).toJson() << "\ninstead.";
}

INSTANTIATE_TEST_SUITE_P(
    IrcMessage, TestIrcMessageHandlerP,
    testing::ValuesIn(testlib::Snapshot::discover(IRC_CATEGORY)));

TEST(TestIrcMessageHandlerP, Integrity)
{
    ASSERT_FALSE(UPDATE_SNAPSHOTS);  // make sure fixtures are actually tested
}

TEST(IrcMessageHandler, RepeatedMessagesAreMarked)
{
    MockApplication app(QString::fromUtf8(SETTINGS_DEFAULT));
    app.settings.repeatMsgEnabled = true;
    app.settings.repeatMsgIgnoreMods = false;
    app.settings.repeatMsgMinLength = 0;
    app.settings.repeatMsgRepetitions = 2;

    auto channel = std::make_shared<TwitchChannel>("clankerino-repeat-test");
    VectorMessageSink sink(channel->sinkTraits());

    const auto now = QDateTime::currentDateTime().toMSecsSinceEpoch();
    const auto makeLine = [&](qint64 ts, const QString &id) {
        return QStringLiteral(
                   "@tmi-sent-ts=%1;id=%2;room-id=1;user-id=2;"
                   "display-name=RepeatUser;badges=;flags=;user-type=;emotes= "
                   ":repeatuser!repeatuser@repeatuser.tmi.twitch.tv "
                   "PRIVMSG #clankerino-repeat-test :hello there")
            .arg(ts)
            .arg(id)
            .toUtf8();
    };

    for (const auto &[ts, id] :
         {std::pair{now, QStringLiteral("repeat-1")},
          std::pair{now + 1000, QStringLiteral("repeat-2")}})
    {
        auto *ircMessage =
            Communi::IrcMessage::fromData(makeLine(ts, id), nullptr);
        ASSERT_NE(ircMessage, nullptr);
        IrcMessageHandler::parseMessageInto(ircMessage, sink, channel.get());
        delete ircMessage;
    }

    ASSERT_EQ(sink.messages().size(), 2);
    const auto &first = sink.messages()[0];
    const auto &second = sink.messages()[1];

    // The first message is not a repeat
    EXPECT_FALSE(first->flags.has(MessageFlag::RepeatedMessage));
    EXPECT_EQ(first->moderatorRepeatCount, 0);

    // The second one is marked, but the mark is not part of the logged text
    EXPECT_TRUE(second->flags.has(MessageFlag::RepeatedMessage));
    EXPECT_EQ(second->moderatorRepeatCount, 2);
    EXPECT_EQ(second->messageText, QStringLiteral("hello there"));

    // Detection is off by default: the same line is not marked
    app.settings.repeatMsgEnabled = false;
    auto *ircMessage = Communi::IrcMessage::fromData(
        makeLine(now + 2000, QStringLiteral("repeat-3")), nullptr);
    ASSERT_NE(ircMessage, nullptr);
    IrcMessageHandler::parseMessageInto(ircMessage, sink, channel.get());
    delete ircMessage;
    ASSERT_EQ(sink.messages().size(), 3);
    EXPECT_FALSE(sink.messages()[2]->flags.has(MessageFlag::RepeatedMessage));
}

TEST(IrcMessageHandler, RepeatedMessagesIgnoreEmotesForMinimumLength)
{
    MockApplication app(QString::fromUtf8(SETTINGS_DEFAULT));
    app.settings.repeatMsgEnabled = true;
    app.settings.repeatMsgIgnoreMods = false;
    app.settings.repeatMsgRepetitions = 2;
    app.settings.repeatMsgSimilarity = 80;
    app.settings.repeatMsgWindowSeconds = 600;

    const auto makeEmoteMap = [](std::initializer_list<QString> names)
        -> std::shared_ptr<const EmoteMap> {
        auto map = std::make_shared<EmoteMap>();
        for (const auto &name : names)
        {
            auto emote = std::make_shared<Emote>();
            emote->name = EmoteName{name};
            map->emplace(emote->name, emote);
        }
        return map;
    };

    app.bttvEmotes.setEmotes(makeEmoteMap({QStringLiteral("bttvGlobal")}));
    app.ffzEmotes.setEmotes(makeEmoteMap({QStringLiteral("ffzGlobal")}));
    app.seventvEmotes.setGlobalEmotes(
        makeEmoteMap({QStringLiteral("sevenGlobal")}));

    VectorMessageSink sink;
    int messageId = 0;

    const auto makeChannel = [&](const QString &name) {
        auto channel = std::make_shared<TwitchChannel>(name);
        channel->setBttvEmotes(makeEmoteMap({QStringLiteral("bttvChan")}));
        channel->setFfzEmotes(makeEmoteMap({QStringLiteral("ffzChan")}));
        channel->setSeventvEmotes(makeEmoteMap({QStringLiteral("sevenChan")}));
        return channel;
    };

    const auto send = [&](const std::shared_ptr<TwitchChannel> &channel,
                          const QString &text, const QString &extraTags) {
        const auto ts = QDateTime::currentDateTime().toMSecsSinceEpoch();
        const auto line =
            QStringLiteral("@tmi-sent-ts=%1;id=emote-repeat-%2;room-id=1;"
                           "user-id=2;display-name=EmoteUser;badges=;"
                           "flags=;user-type=;%3 "
                           ":emoteuser!emoteuser@emoteuser.tmi.twitch.tv "
                           "PRIVMSG #%4 :%5")
                .arg(ts)
                .arg(++messageId)
                .arg(extraTags)
                .arg(channel->getName(), text)
                .toUtf8();
        auto *ircMessage = Communi::IrcMessage::fromData(line, nullptr);
        EXPECT_NE(ircMessage, nullptr);
        const auto previousCount = sink.messages().size();
        if (ircMessage != nullptr)
        {
            IrcMessageHandler::parseMessageInto(ircMessage, sink,
                                                channel.get());
            delete ircMessage;
        }
        EXPECT_EQ(sink.messages().size(), previousCount + 1);
        return sink.messages().back();
    };

    const auto marked = [](const MessagePtr &message) {
        return message->flags.has(MessageFlag::RepeatedMessage);
    };

    // This message is 74 characters long; the six emotes account for 54 of
    // them. The non-emote part is 14 characters: the token "subNoAccess"
    // (which looks like an emote the sender cannot use), the space between
    // the two remaining tokens, and "xx". Spaces that only surrounded the
    // removed emotes are trimmed.
    const QString mixed = QStringLiteral(
        "bttvGlobal ffzGlobal sevenGlobal bttvChan ffzChan sevenChan "
        "subNoAccess xx");

    // Without the option, the raw length (74) passes a 30 character minimum.
    {
        auto channel = makeChannel(QStringLiteral("clankerino-emote-raw"));
        app.settings.repeatMsgIgnoreEmotes = false;
        app.settings.repeatMsgMinLength = 30;
        send(channel, mixed, QStringLiteral("emotes="));
        EXPECT_TRUE(marked(send(channel, mixed, QStringLiteral("emotes="))));
    }

    // With the option, only 14 characters remain, so the same message is too
    // short to be counted.
    {
        auto channel = makeChannel(QStringLiteral("clankerino-emote-ignore"));
        app.settings.repeatMsgIgnoreEmotes = true;
        app.settings.repeatMsgMinLength = 30;
        send(channel, mixed, QStringLiteral("emotes="));
        EXPECT_FALSE(marked(send(channel, mixed, QStringLiteral("emotes="))));
    }

    // A 13 character minimum is below the 14 remaining characters. This also
    // proves the unusable "subNoAccess" token still counts as text (without
    // it the emote-free text would be shorter than 13 characters).
    {
        auto channel = makeChannel(QStringLiteral("clankerino-emote-short"));
        app.settings.repeatMsgIgnoreEmotes = true;
        app.settings.repeatMsgMinLength = 13;
        send(channel, mixed, QStringLiteral("emotes="));
        EXPECT_TRUE(marked(send(channel, mixed, QStringLiteral("emotes="))));
    }

    // A message that only consists of emotes has length 0 after the emotes
    // are removed, even if the spaces between them would otherwise reach the
    // minimum on their own.
    {
        auto channel =
            makeChannel(QStringLiteral("clankerino-emote-only-many"));
        app.settings.repeatMsgIgnoreEmotes = true;
        app.settings.repeatMsgMinLength = 20;

        QStringList emoteLine;
        for (int i = 0; i < 25; i++)
        {
            emoteLine.append(QStringLiteral("bttvChan"));
        }
        const auto text = emoteLine.join(u' ');

        send(channel, text, QStringLiteral("emotes="));
        EXPECT_FALSE(marked(send(channel, text, QStringLiteral("emotes="))));

        // The same line is long enough when the option is off.
        auto rawChannel =
            makeChannel(QStringLiteral("clankerino-emote-only-many-raw"));
        app.settings.repeatMsgIgnoreEmotes = false;
        send(rawChannel, text, QStringLiteral("emotes="));
        EXPECT_TRUE(marked(send(rawChannel, text, QStringLiteral("emotes="))));
    }

    // Every emote source is recognized on its own. Each message leaves only
    // "xx" (2 characters) when its emote is removed, so a 6 character
    // minimum rejects it with the option on and accepts it with the option
    // off (the raw messages are at least 9 characters).
    struct EmoteCase {
        QString name;
        QString text;
    };
    for (const auto &emoteCase : std::initializer_list<EmoteCase>{
             {QStringLiteral("clankerino-emote-bttv-chan"),
              QStringLiteral("bttvChan xx")},
             {QStringLiteral("clankerino-emote-ffz-chan"),
              QStringLiteral("ffzChan xx")},
             {QStringLiteral("clankerino-emote-seven-chan"),
              QStringLiteral("sevenChan xx")},
             {QStringLiteral("clankerino-emote-ffz-global"),
              QStringLiteral("ffzGlobal xx")},
             {QStringLiteral("clankerino-emote-seven-global"),
              QStringLiteral("sevenGlobal xx")},
         })
    {
        {
            auto channel = makeChannel(emoteCase.name);
            app.settings.repeatMsgIgnoreEmotes = true;
            app.settings.repeatMsgMinLength = 6;
            send(channel, emoteCase.text, QStringLiteral("emotes="));
            EXPECT_FALSE(marked(
                send(channel, emoteCase.text, QStringLiteral("emotes="))))
                << emoteCase.text.toStdString();
        }
        {
            auto channel = makeChannel(emoteCase.name + QStringLiteral("-raw"));
            app.settings.repeatMsgIgnoreEmotes = false;
            app.settings.repeatMsgMinLength = 6;
            send(channel, emoteCase.text, QStringLiteral("emotes="));
            EXPECT_TRUE(marked(
                send(channel, emoteCase.text, QStringLiteral("emotes="))))
                << emoteCase.text.toStdString();
        }
    }

    // Emote names are case sensitive: the wrong case is not an emote, so its
    // text counts.
    {
        auto channel = makeChannel(QStringLiteral("clankerino-emote-case"));
        app.settings.repeatMsgIgnoreEmotes = true;
        app.settings.repeatMsgMinLength = 12;
        send(channel, QStringLiteral("bttvglobal xx"),
             QStringLiteral("emotes="));
        EXPECT_TRUE(marked(send(channel, QStringLiteral("bttvglobal xx"),
                                QStringLiteral("emotes="))));
    }

    // ... while the correctly cased emote is recognized, making the message
    // too short for the same minimum.
    {
        auto channel = makeChannel(QStringLiteral("clankerino-emote-case-ok"));
        app.settings.repeatMsgIgnoreEmotes = true;
        app.settings.repeatMsgMinLength = 12;
        send(channel, QStringLiteral("bttvGlobal xx"),
             QStringLiteral("emotes="));
        EXPECT_FALSE(marked(send(channel, QStringLiteral("bttvGlobal xx"),
                                 QStringLiteral("emotes="))));
    }

    // Twitch emotes come from the message tags. "Kappa xx" is 8 characters;
    // with the emote tag only "xx" (2 characters) remains.
    {
        auto channel = makeChannel(QStringLiteral("clankerino-emote-twitch"));
        app.settings.repeatMsgIgnoreEmotes = true;
        app.settings.repeatMsgMinLength = 6;
        send(channel, QStringLiteral("Kappa xx"),
             QStringLiteral("emotes=25:0-4"));
        EXPECT_FALSE(marked(send(channel, QStringLiteral("Kappa xx"),
                                 QStringLiteral("emotes=25:0-4"))));
    }

    // Multiple Twitch emotes are all removed from the length.
    {
        auto channel =
            makeChannel(QStringLiteral("clankerino-emote-twitch-multi"));
        app.settings.repeatMsgIgnoreEmotes = true;
        app.settings.repeatMsgMinLength = 6;
        send(channel, QStringLiteral("Kappa Kappa xx"),
             QStringLiteral("emotes=25:0-4,6-10"));
        EXPECT_FALSE(marked(send(channel, QStringLiteral("Kappa Kappa xx"),
                                 QStringLiteral("emotes=25:0-4,6-10"))));
    }

    // Twitch emotes and BTTV/FFZ/7TV emotes in the same message are all
    // removed from the length.
    {
        auto channel =
            makeChannel(QStringLiteral("clankerino-emote-mixed-sources"));
        app.settings.repeatMsgIgnoreEmotes = true;
        app.settings.repeatMsgMinLength = 7;
        const QString mixedSources =
            QStringLiteral("Kappa bttvChan ffzChan sevenChan xx");
        send(channel, mixedSources, QStringLiteral("emotes=25:0-4"));
        EXPECT_FALSE(marked(
            send(channel, mixedSources, QStringLiteral("emotes=25:0-4"))));
    }

    // A reply mention is stripped from the content, and the emote tag is
    // shifted by that offset. The emote must still be removed.
    {
        auto channel = makeChannel(QStringLiteral("clankerino-emote-reply"));
        app.settings.repeatMsgIgnoreEmotes = true;
        app.settings.repeatMsgMinLength = 6;
        const QString replyTags = QStringLiteral(
            "emotes=25:8-12;reply-parent-display-name=Parent;"
            "reply-parent-msg-id=parent-id;reply-parent-user-id=3;"
            "reply-parent-user-login=parent;");
        send(channel, QStringLiteral("@Parent Kappa xx"), replyTags);
        EXPECT_FALSE(marked(
            send(channel, QStringLiteral("@Parent Kappa xx"), replyTags)));
    }

    // A sender without access to that emote gets no emote tag, so the text
    // counts (e.g. subscriber emotes of other channels).
    {
        auto channel = makeChannel(QStringLiteral("clankerino-emote-noaccess"));
        app.settings.repeatMsgIgnoreEmotes = true;
        app.settings.repeatMsgMinLength = 6;
        send(channel, QStringLiteral("Kappa xx"), QStringLiteral("emotes="));
        EXPECT_TRUE(marked(send(channel, QStringLiteral("Kappa xx"),
                                QStringLiteral("emotes="))));
    }
}

TEST(IrcMessageHandler, FilterHighlightOnRepeatCount)
{
    MockApplication app(QString::fromUtf8(SETTINGS_DEFAULT));
    app.settings.repeatMsgEnabled = true;
    app.settings.repeatMsgIgnoreMods = false;
    app.settings.repeatMsgMinLength = 0;
    app.settings.repeatMsgRepetitions = 2;

    // Filter highlights can refer to the moderator repeat count
    highlights::FilterHighlight rule{highlights::generateID()};
    rule.setFilterText("message.repeat_count >= 2");
    rule.outcome.alert = false;
    rule.outcome.showInMentions = false;
    const QColor highlightColor(255, 0, 0, 128);
    rule.outcome.setBackgroundColor(highlightColor);
    app.settings.sharedHighlights.append(rule);

    // sharedHighlights notifies the controller with a delay so it can batch
    // changes. Wait for the highlight checks to be rebuilt.
    QTest::qWait(200);

    auto channel = std::make_shared<TwitchChannel>("clankerino-filter-repeat");
    VectorMessageSink sink(channel->sinkTraits());

    const auto now = QDateTime::currentDateTime().toMSecsSinceEpoch();
    const auto makeLine = [&](qint64 ts, const QString &id) {
        return QStringLiteral(
                   "@tmi-sent-ts=%1;id=%2;room-id=1;user-id=2;"
                   "display-name=RepeatUser;badges=;flags=;user-type=;emotes= "
                   ":repeatuser!repeatuser@repeatuser.tmi.twitch.tv "
                   "PRIVMSG #clankerino-filter-repeat :hello there")
            .arg(ts)
            .arg(id)
            .toUtf8();
    };

    for (const auto &[ts, id] :
         {std::pair{now, QStringLiteral("filter-1")},
          std::pair{now + 1000, QStringLiteral("filter-2")}})
    {
        auto *ircMessage =
            Communi::IrcMessage::fromData(makeLine(ts, id), nullptr);
        ASSERT_NE(ircMessage, nullptr);
        IrcMessageHandler::parseMessageInto(ircMessage, sink, channel.get());
        delete ircMessage;
    }

    ASSERT_EQ(sink.messages().size(), 2);
    const auto &first = sink.messages()[0];
    const auto &second = sink.messages()[1];

    // The first message has no repeat count, so the filter does not match
    EXPECT_FALSE(first->flags.has(MessageFlag::Highlighted));
    EXPECT_EQ(first->moderatorRepeatCount, 0);

    // The second message is the second repeat, so the filter highlight fires
    // with the configured red background color
    EXPECT_TRUE(second->flags.has(MessageFlag::Highlighted));
    EXPECT_EQ(second->moderatorRepeatCount, 2);
    ASSERT_NE(second->highlightColor, nullptr);
    EXPECT_EQ(*second->highlightColor, highlightColor);
}

TEST(IrcMessageHandler, RecentMessagesDoNotUpdateCurrentUserState)
{
    MockApplication app(QString::fromUtf8(SETTINGS_DEFAULT));
    initializeHelix(&app.helix);
    auto &accounts = app.getAccounts()->twitch;
    accounts.accounts.append(
        std::make_shared<TwitchAccount>("forsenwiki", "", "", "405330073"));
    accounts.load();
    accounts.currentUsername = "forsenwiki";
    ASSERT_EQ(accounts.getCurrent()->getUserId(), "405330073");

    auto channel = std::make_shared<TwitchChannel>("pajlada");
    ASSERT_FALSE(channel->isVip());
    const QByteArray data =
        "@tmi-sent-ts=1790452460376;id=863f60c5-3de6-4ecf-b2ff-20cdd85c12e9;"
        "room-id=11148817;user-id=405330073;display-name=forsenWiki;"
        "badges=vip/1;badge-info=;flags=;user-type=;emotes= "
        ":forsenwiki!forsenwiki@forsenwiki.tmi.twitch.tv "
        "PRIVMSG #pajlada :peepoZ";

    // A message that isn't from a live sink does not set vip status
    auto *historyMessage = Communi::IrcMessage::fromData(data, nullptr);
    ASSERT_NE(historyMessage, nullptr);
    VectorMessageSink historySink({}, MessageFlag::RecentMessage);
    IrcMessageHandler::parseMessageInto(historyMessage, historySink,
                                        channel.get());
    delete historyMessage;
    ASSERT_EQ(historySink.messages().size(), 1);
    EXPECT_FALSE(channel->isVip());

    // The same message parsed from a live sink sets vip status
    auto *liveMessage = Communi::IrcMessage::fromData(data, nullptr);
    ASSERT_NE(liveMessage, nullptr);
    VectorMessageSink liveSink(channel->sinkTraits());
    IrcMessageHandler::parseMessageInto(liveMessage, liveSink, channel.get());
    delete liveMessage;
    ASSERT_EQ(liveSink.messages().size(), 1);
    EXPECT_TRUE(channel->isVip());
}

TEST_P(TestIrcMessageHandlerP, CloneElements)
{
    auto channel = makeMockTwitchChannel(u"pajlada"_s, *this->snapshot);

    VectorMessageSink sink;

    for (auto prevInput : this->snapshot->param("prevMessages").toArray())
    {
        auto *ircMessage = Communi::IrcMessage::fromData(
            prevInput.toString().toUtf8(), nullptr);
        ASSERT_NE(ircMessage, nullptr);
        IrcMessageHandler::parseMessageInto(ircMessage, sink, channel.get());
        delete ircMessage;
    }

    auto *ircMessage =
        Communi::IrcMessage::fromData(this->snapshot->inputUtf8(), nullptr);
    ASSERT_NE(ircMessage, nullptr);
    IrcMessageHandler::parseMessageInto(ircMessage, sink, channel.get());
    delete ircMessage;

    for (const auto &message : sink.messages())
    {
        for (const auto &original : message->elements)
        {
            auto originalObj = original->toJson();
            auto clonedObj = original->clone()->toJson();
            ASSERT_EQ(originalObj, clonedObj)
                << "\noriginal:\n"
                << QJsonDocument(originalObj).toJson() << "\ncloned:\n"
                << QJsonDocument(clonedObj).toJson();
        }
    }
}
