<p align="center"><img src="assets/icon.png" width="160" alt="LisaIPTV"></p>

<h1 align="center">LisaIPTV for LG webOS and Windows</h1>

<p align="center">A native IPTV app for LG TVs and Windows PCs. Sign in with your own IPTV account and watch its channels, films and series.</p>

<p align="center"><img src="docs/iptv/home.png" width="720" alt="Home (test data)"></p>

LisaIPTV ships with no channels and no content: you need your own IPTV subscription, from a provider that gives you a
**server address, username and password** (an "Xtream Codes" account).

> **Status:** installed and playing on an LG TV with webOS 10. Other webOS versions have not been tried.
> The Windows version is new: tested on one Windows 11 PC, with test streams.
>
> **On a PC?** Go to [Install on Windows](#install-on-windows).

## Install on your LG TV

**You need**
- an LG TV with webOS 3 or later
- a computer on the same network as the TV
- the file `tv.lisaiptv.app_1.0.4_arm.ipk` from this repository's [Releases](../../releases) page

### 1. Turn on Developer Mode on the TV
1. Make a free LG developer account on the [webOS TV developer site](https://webostv.developer.lge.com/).
2. On the TV, open the **LG Content Store**, search for **Developer Mode** and install it.
3. Open **Developer Mode** and sign in with that account.
4. Turn **Dev Mode Status** on. The TV restarts.
5. Open **Developer Mode** again and turn **Key Server** on. Note the TV's **IP address** and **passphrase**, and leave this screen open.

### 2. Install the app from the computer
**The easy way, with a window**
1. Install [Device Manager for webOS](https://github.com/webosbrew/dev-manager-desktop/releases) on the computer and open it.
2. Choose **Add Device** and type the TV's IP address and passphrase.
3. Open the TV's **Apps** page, choose **Install**, and pick the `.ipk` file.

**Or with commands** ([Node.js](https://nodejs.org/) needed)
```
npm install -g @webos-tools/cli
ares-setup-device
```
Choose **add**: a name (`tv`), the TV's IP address, port `9922`, user `prisoner`. Then:
```
ares-novacom --device tv --getkey
ares-install --device tv tv.lisaiptv.app_1.0.4_arm.ipk
ares-launch --device tv tv.lisaiptv.app
```
`--getkey` asks for the passphrase shown on the TV (capital letters matter).

### 3. Sign in
Open **LisaIPTV** on the TV and type your server (for example `http://server.com:8080`), username and password. Or scan the
code on the screen with a phone on the same Wi-Fi and type them there. A playlist link such as
`http://server.com/get.php?username=...&password=...` pasted as the server fills in all three.

### 4. Sharp pictures for Arabic titles (optional)
Films and series with Arabic names, Egyptian ones included, get their large backdrops from [TMDB](https://www.themoviedb.org),
which needs a free key of your own:
1. Make a free account at themoviedb.org, open [its API page](https://www.themoviedb.org/settings/api), request a personal key and copy it.
2. On the TV open **Settings > Keys > Artwork from TMDB**, scan the code with your phone and paste the key.
3. Restart the app.

### Good to know
- **Developer Mode runs out.** When it does, the TV removes apps installed this way. Open the Developer Mode app now and then and press **Extend**.
- **Updating:** install the newer `.ipk` over the old one. The app does not update itself.
- **Removing:** like any other app, or `ares-install --device tv --remove tv.lisaiptv.app`.

### If something goes wrong
| Problem | Try |
|---|---|
| The computer cannot find the TV | Same network for both, Key Server on, and the IP address as the TV shows it now |
| The passphrase is refused | Turn Key Server off and on, and type it again exactly |
| "Wrong username or password" | Check the three fields with your provider; the port (`:8080`) belongs to the server |
| A channel does not start | Stop the account on other devices: many accounts allow one connection |
| A plain `.m3u` link does not work | Only Xtream Codes accounts work, not a playlist file alone |

## Install on Windows
For Windows 10 (version 1903 or later) and Windows 11, 64-bit. Get one of these from the
[LisaIPTV for Windows release](../../releases/tag/windows-v1.0.4):
- **`LisaIPTV-1.0.4-windows-x64-setup.exe`** installs it for you, with a Start menu and a desktop shortcut. No administrator rights needed.
- **`LisaIPTV-1.0.4-windows-x64.zip`** needs no installing: unpack the whole folder and open `LisaIPTV.exe` in it.

**"Windows protected your PC"** may appear the first time, because the program is not signed with a paid certificate.
If the file came from this page, choose **More info**, then **Run anyway**. The release lists each file's SHA-256, to compare with
`Get-FileHash <file>` in PowerShell.

Then type your server, username and password, as on the TV.

| Key | Does |
|---|---|
| Arrows, Enter | Move, choose (hold Enter for more options) |
| Esc or Backspace | Back |
| Space | Pause, play |
| `,` and `.` | Rewind, fast forward |
| Page Up, Page Down | Next and previous channel |
| F1 to F4 | The remote's red, green, yellow and blue keys |
| F11 or Alt+Enter | Full screen |

The mouse works too; its right button is Back.

**Good to know**
- Your login, settings and places are in `%LOCALAPPDATA%\LisaIPTV`, **unencrypted**. Uninstalling asks whether to remove them.
- To update, run the newer setup over the old one. The program does not update itself.
- For Arabic titles, **Settings > Keys > Artwork from TMDB** opens a page in your browser to paste the key into.

**Not in the Windows version:** the poster in the TV's apps row, signing in by phone, casting to it, game controllers, torrents and
seek previews. HDR films are shown in ordinary colours. Some help texts still speak of the TV and its remote.

## What it does
- Live channels, films and series, by your provider's own categories, with search, favourites, a library and continue watching
- Films and episodes carry on from where you left them, each with a progress bar, and get a check mark once finished
- Up to five profiles, subtitles and audio choice, playback speed, next episode, a screen saver
- **Sharper pictures:** posters, backdrops and title logos in high resolution where the title can be found; channel logos and titles that are not found keep the provider's picture. With a TMDB key, Arabic names are looked up too
- **Popular now** (needs a TMDB key): the first row on Home mixes films and series popular in the Middle East, of any year, that your provider has
- **Latest**: with a TMDB key, new films and series in the Middle East come first, then the rest of what your provider added last
- **Match summaries** stay out of the film and series rows; search still finds them
- **A poster in the TV's apps row** (TV only, needs a TMDB key): the first popular title gets its own icon next to LisaIPTV, which opens the app on it. It is renewed when the app is opened
- 28 languages, Arabic included; a few of the new texts are in English only

## Privacy
- Your login goes to your IPTV provider only. It is kept **unencrypted** in the app's folder on the TV or PC, and most providers use plain `http`, so do not reuse a password from somewhere else.
- Film and series **titles** are sent to Cinemeta, Metahub and TMDB to find pictures. **Settings > Channels and titles > Sharper pictures** turns that off. Some extras (skip times, trailers, subtitles, ratings) ask other public services about a title.
- This build sends no device or crash reports.

## Limits
- With an account limited to one connection there are no seek previews, and embedded subtitles are the ones the TV itself finds.
- Not every title is on TMDB, very new series least of all.
- DTS sound: the package does not include the DTS converter, so a film whose only sound is DTS may play without sound on TVs that do not support DTS.
- Menus and artwork are drawn at 1080p on the TV, and at the window's size on Windows. Video plays at the resolution the provider sends.

## Build it yourself
With [Docker](https://www.docker.com/):
```
docker build -t origin-iptv-build - < tools/docker/Dockerfile
tools/docker/run.sh tools/package.sh          # makes dist/tv.lisaiptv.app_1.0.4_arm.ipk
tools/docker/run.sh tests/iptv/run.sh         # tests the IPTV code against a stand-in provider
```
The Windows program is made in the same box. Fetch its libraries first (Git Bash; about 57 MB, checked against known SHA-256 values):
```
tools/win-libs.sh
tools/docker/run.sh tools/package-win.sh      # makes dist/LisaIPTV-1.0.4-windows-x64.zip, and the setup where makensis is installed
```
To try the TV version in a window on Windows 11 (Docker Desktop, WSL 2), run `powershell -ExecutionPolicy Bypass -File .\try.ps1` after the first
line above. Its keys are listed at the top of that file.

The IPTV code is `src/core/iptv.c`, the artwork search `src/core/art.c`.

## Credits and licence
LisaIPTV is an unofficial, modified version (December 2026) of [Stremio Origin for webOS](https://github.com/stremio-origin/webos). Its interface,
animations, sounds and most of its code are that project's work; the sign-in, the IPTV source, the artwork search, the name,
the icon and the colours are new. It is not made, supported or endorsed by Stremio Origin, Stremio or LG. The original
README, with its full credits, is in [docs/ORIGINAL-README.md](docs/ORIGINAL-README.md).

Licensed under [GPL-3.0](LICENSE), as the original. Other components: [third_party/licenses/README.txt](third_party/licenses/README.txt); on
Windows also mpv, FFmpeg, SDL and curl: [pkg/windows/licenses/README.txt](pkg/windows/licenses/README.txt).

This product uses the TMDB API but is not endorsed or certified by TMDB.
