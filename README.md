# Clankerino

> ⚠️ **Disclaimer:** This is vibecoded slop and may become unmaintained at any
> time. Use it at your own risk. For important work, use official Chatterino.

Clankerino is a personal fork of [Chatterino 2](https://github.com/Chatterino/chatterino2).
A few behaviors come from [Chatty](https://github.com/chatty/chatty) and
[BetterTTV](https://github.com/night/betterttv). Timeout and ban reasons, and
the 7TV emote cache, were added here. For everything else, the
[Chatterino wiki](https://wiki.chatterino.com/) still applies.

On Windows, settings, logs and cache are in `%APPDATA%\Clankerino`, not in
Chatterino's folder.

## Downloads

Each push to `master` updates the
[nightly release](https://github.com/JDuesterhus/clankerino/releases/tag/nightly-build).

- [Windows](https://github.com/JDuesterhus/clankerino/releases/download/nightly-build/chatterino-windows-x86-64-Qt-6.8.3.zip)
- [Ubuntu 22.04](https://github.com/JDuesterhus/clankerino/releases/download/nightly-build/Chatterino-ubuntu-22.04-x86_64.deb)
- [Ubuntu 24.04](https://github.com/JDuesterhus/clankerino/releases/download/nightly-build/Chatterino-ubuntu-24.04-x86_64.deb)
- [Ubuntu 26.04](https://github.com/JDuesterhus/clankerino/releases/download/nightly-build/Chatterino-ubuntu-26.04-x86_64.deb)
- [macOS](https://github.com/JDuesterhus/clankerino/releases/download/nightly-build/chatterino-macos-Qt-6.11.1.dmg)

FreeBSD has no prebuilt package. `scripts/build.sh` builds it.

## Added features

### From Chatty

**Scroll to the bottom after inactivity.** Settings → General, off by default.
After you scroll up, chat returns to the bottom once you leave the scrollbar
alone for that many seconds. New messages do not reset the wait. Only main
chat, not usercards, search, or reply threads.

**Require `@@` before a mention is sent as a reply.** Settings → General, on
by default. `@user` is a normal message. `@@user` replies to that user's latest
message. Turn it off and a leading `@user` replies as well.

**Repeated messages.** Settings → Moderation, off by default. A near-duplicate
line is marked ` (xN)`. Nothing is hidden. There is a similarity threshold, a
minimum length, and an option to leave emotes out of that length. The count is
available to filters and highlights as `message.repeat_count`.

### From BetterTTV

**Timeout picker on username right-click.** Settings → Moderation → Moderation
buttons, on by default. As a moderator, right-click a name and pick ban,
timeout, purge or delete by how high you click. Higher is longer. Shift-click
asks for a reason. Anyone who is not a moderator still gets the normal menu.

### Added here

**Timeout and ban reasons.** Settings → Moderation, off by default. A timeout
or ban sent without a reason gets one from a list you keep on that page. A
reason you typed yourself is left alone. Each entry can apply to timeouts,
bans, or both, in order or at random.

**7TV emote cache.** A channel's 7TV set is kept for 24 hours, so reopening the
same tabs does not download it again. Live adds, removes and renames still
apply. Reload emotes always downloads.

## Building

From the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1
```

```sh
./scripts/build.sh
```

The PowerShell script is Windows. The shell script covers Linux, macOS and
FreeBSD. Dependencies are unchanged from Chatterino. See
[Windows](BUILDING_ON_WINDOWS.md), [Linux](BUILDING_ON_LINUX.md),
[macOS](BUILDING_ON_MAC.md) and [FreeBSD](BUILDING_ON_FREEBSD.md).

On Windows the program is `build/bin/clankerino.exe`. The CMake target is still
called `chatterino`. A plain build has no Qt runtime next to it, so
double-clicking the exe fails until you deploy that once:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\deploy-windows.ps1
```

Run it again after switching Qt versions. `-QtDir`, `-OpenSslDir` and
`-BuildDir` override the defaults.

To pull Chatterino updates:

```powershell
git remote add upstream https://github.com/Chatterino/chatterino2.git
git fetch upstream
git merge upstream/master
```

## Credits

The client is [Chatterino](https://github.com/Chatterino/chatterino2), by its
contributors. Scroll-to-bottom, `@@` replies and repeated messages follow
Chatty (tduva). The timeout picker follows BetterTTV (NightDev). Those were
reimplemented here. Timeout and ban reasons and the 7TV cache are original
to this fork.

## License

MIT, same as Chatterino. See [LICENSE](LICENSE).
