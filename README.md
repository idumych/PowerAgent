# PowerAgent

![PowerAgent: a native window for OpenCode on Renku OS, VitruvianOS and Linux](docs/hero.png)

**A native window for [OpenCode](https://opencode.ai), the open-source coding agent**, on
[Renku OS](https://github.com/RenkuOS/Source) (a fork of Haiku), on
[VitruvianOS](https://v-os.dev) (V\OS), a BeOS-like OS based on Linux, and on Linux
through [Hokku](https://github.com/idumych/hokku).

PowerAgent is written in C++ against the BeAPI. It runs OpenCode's own server and talks to it
the way OpenCode's own clients do: you pick a folder, write what you want done, and watch
the agent's reply stream in, with every command and file it touches. When the agent needs
permission, PowerAgent asks you in an alert.

> **[Download PowerAgent 0.1.0](https://github.com/idumych/PowerAgent/releases/tag/v0.1.0)** for
> Renku OS (x86_64, arm64), VitruvianOS (amd64, arm64) and Linux (x86_64, aarch64).
> Renku: `pkgman install ./poweragent-0.1.0-1-x86_64.hpkg` ·
> VitruvianOS: `sudo apt install ./poweragent_0.1.0-1_amd64.deb` (or `_arm64.deb`) ·
> Linux: `chmod +x PowerAgent-0.1.0-x86_64.AppImage && ./PowerAgent-0.1.0-x86_64.AppImage`.
> On VitruvianOS and Linux, also install OpenCode from https://opencode.ai. On Renku arm64,
> connect to an OpenCode server on another computer (Settings…). [Status](#status) says what
> has been tested.
>
> On Renku OS, PowerAgent is also in [Spritz Depot](https://spritzdepot.desktoponfire.com/app/io.github.idumych.poweragent), which installs it and follows new releases.

## Where it comes from

OpenCode ([anomalyco/opencode](https://github.com/anomalyco/opencode), MIT) is a coding agent
with a terminal, desktop and web interface, and a server they all talk to. PowerAgent is a
fourth interface, a native one, written from scratch against that server's HTTP API.

On Renku OS x86_64 the package also includes **OpenCode's server**: upstream's release,
rebuilt from source as a Node.js bundle (upstream's own binaries need Bun, which Renku
doesn't have), with one small patch, and run on Renku's Node.js 24. The script and patch are
in [`server/`](server).

PowerAgent is **not affiliated with or endorsed by the OpenCode project**. It follows the
[Haiku Human Interface Guidelines](https://www.haiku-os.org/community/getting-involved/designing/).

## Features

- **Sessions:** OpenCode's sessions in a list, newest first; a new session works in the
  folder you choose (Session > Choose folder…).
- **The conversation:** your messages, the agent's replies as they stream in, and each tool
  it runs (`shell: ls`, `read: src/main.cpp`) with the first lines of its output.
- **Permissions:** when OpenCode's rules say to ask, an alert offers "Deny", "Always allow"
  and "Allow once".
- **Stop:** interrupts the agent.
- **A server elsewhere:** Settings… can connect to an OpenCode server on another computer
  instead of starting one (needed on Renku arm64, which has no Node.js).
- PowerAgent uses OpenCode's own settings (models, providers, keys, permissions): set them up
  as OpenCode's documentation says, in `~/config/settings/opencode/opencode.json` on Renku.

## Screenshots

Taken while testing 0.1.0 against a fake model, in QEMU VMs (Renku OS, VitruvianOS) and under
Xvfb (Linux).

| | |
|---|---|
| ![PowerAgent on Renku OS: a reply and a shell command with its output](docs/screenshots/renku-chat.png) | ![PowerAgent on VitruvianOS](docs/screenshots/vos-chat.png) |
| **Renku OS x86_64**: OpenCode's bundled server, a reply and a shell command | **VitruvianOS amd64**: the same, with the user's `opencode` |
| ![PowerAgent on Linux](docs/screenshots/linux-chat.png) | ![Settings: connect to an OpenCode server](docs/screenshots/renku-arm64-settings.png) |
| **Linux x86_64** (X11, through Hokku) | **Renku OS arm64**: Settings, connecting to a server on another computer |

## Status

| Part | State |
|---|---|
| Portable core (`src/core/`) | 173 unit tests pass on the host (`make test`); `make live-test` also drives a real `opencode serve` |
| OpenCode's server on Renku x86_64 | Works on hrev60072+4281 with Node.js 24.21: sessions, streamed replies, shell commands, permissions |
| The window | Tested on every platform below: a reply, a shell command after "Allow once", quitting stops the server |
| `.hpkg` packages | Renku x86_64 tested; Renku arm64 tested on emulated arm64, as a client of a server on another computer |
| `.deb` packages for VitruvianOS | amd64 tested; arm64 tested on emulated arm64 |
| AppImage for Linux | x86_64 tested under X11 (Xvfb), started under Wayland in CI; aarch64 only started (X11, Wayland) in CI |

**Known limits:**
- Renku OS needs a build from 16 December 2026 or later: older ones crash Node.js
  (`posix_madvise(MADV_FREE)` was refused).
- No terminal panes and no file watching on Renku: OpenCode's native modules for them are
  Linux binaries.
- Renku arm64 can't run OpenCode's server: PowerAgent connects to one on another computer.
- No model picker yet: OpenCode's config chooses the model.

## Platforms

| Platform | State |
|---|---|
| Renku OS x86_64 | Tested (QEMU VM, hrev60072+4281); includes OpenCode's server |
| Renku OS arm64 | Client only (no Node.js); tested on emulated arm64 |
| VitruvianOS 0.7, amd64 and arm64 | Tested (arm64 emulated); uses the `opencode` you install from opencode.ai |
| Linux (through Hokku), x86_64 and aarch64 | x86_64 tested; aarch64 only started in CI; uses the `opencode` you install from opencode.ai |

## Using it

- Start PowerAgent from the Deskbar (Applications). It starts OpenCode's server, which takes
  some seconds; the status line says "Ready" when it's up.
- Write in the field at the bottom and press Enter (Shift+Enter starts a new line).
- On another computer's server: run
  `OPENCODE_SERVER_PASSWORD=<password> opencode serve --hostname 0.0.0.0 --port 4096` there,
  then PowerAgent > Settings… > "Connect to an OpenCode server".

| Keys | Action |
|---|---|
| Enter | Send |
| Alt+N | New session |
| Alt+O | Choose the folder for new sessions |
| Alt+, | Settings |
| Alt+Q | Quit (stops the server PowerAgent started) |

## Building

On Renku OS:

    pkgman install haiku_devel nodejs24 ripgrep
    make && make test
    ./PowerAgent        # needs an `opencode` command: see server/

The `.hpkg` packages are cross-built on Linux (`.github/workflows/hpkg.yml`):

    sh server/build-bundle.sh                                   # OpenCode's server, x86_64 only
    sh tools/haiku-cross/make-sysroot.sh x86_64 ~/.cache/haiku-cross/x86_64
    . ~/.cache/haiku-cross/x86_64/env.sh && sh packaging/build-hpkg-cross.sh

## How it's built

- `src/core/`: no Haiku headers. A small JSON reader and writer, an HTTP/1.1 client for the
  local server (Basic auth, chunked bodies, server-sent events), OpenCode's v2 API as plain
  structs, and starting `opencode serve` on a free port with a fresh password.
- `src/haiku/`: the window, and a `BLooper` that makes the requests and forwards the event
  stream, so the window never waits.
- `server/`: OpenCode's server for Renku: the bundle build, the patch, and the `opencode`
  command, which keeps OpenCode's files in Renku's folders.
- `tests/`: unit tests against recorded server answers, a fake OpenAI-compatible model, and
  a live test against the real server.

## Licence

PowerAgent is under the MIT licence ([LICENSE](LICENSE)). OpenCode, which the Renku x86_64
package includes, is under the MIT licence too (`/boot/system/lib/opencode/LICENSE`).
