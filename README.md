# T3DS

A native Nintendo 3DS client for T3 Code. Read a thread on the top screen, use the lower screen to switch projects, and send work to a computer on your tailnet. The 3DS connects directly over Tailscale. Your computer runs the code.

**[Play the demo](https://dappermickie.github.io/T3DS/#live)** · [Download](https://github.com/DapperMickie/T3DS/releases/latest) · [Pair a computer](#pair-a-computer) · [Controls](#controls) · [Mobile feature comparison](docs/mobile-parity.md)

[![A PC message moves the selected thread into Working as Get-Content runs](docs/screenshots/live.png)](https://dappermickie.github.io/T3DS/#live)

**[Watch a run start on the PC](https://dappermickie.github.io/T3DS/#live)**. Leave the controls alone for ten seconds. The selected thread moves into Working, a single line shows the current tool, and the reply streams onto the upper screen. Choose **Replay** to try it again.

**Click any screenshot to try that screen.** Use the virtual buttons, drag the lower screen or press the arrow keys, Enter and Escape. Q and E switch tabs. The [simulator](sim/README.md) runs the app’s own drawing and input code with sample data. It works offline and never connects to your machines. The handheld uses its system font.

## Take a tour

The Projects and Threads lists follow the connected host, even with no conversation open. The selection follows a thread as it moves between groups. An amber refresh icon means the client is reconnecting or catching up. Scroll up to read while an answer arrives. Tap the down arrow beside Reply or press **A** on the open thread to catch up.

| Conversation | Current tool | Streaming reply |
| :---: | :---: | :---: |
| [![Conversation](docs/screenshots/thread.png)](https://dappermickie.github.io/T3DS/#thread) | [![One line of tool activity](docs/screenshots/activity.png)](https://dappermickie.github.io/T3DS/#activity) | [![An answer arriving](docs/screenshots/stream.png)](https://dappermickie.github.io/T3DS/#stream) |

| Projects | Thread groups | Thread actions |
| :---: | :---: | :---: |
| [![Projects on both 3DS screens](docs/screenshots/sidebar.png)](https://dappermickie.github.io/T3DS/#projects) | [![Thread groups on both 3DS screens](docs/screenshots/threads.png)](https://dappermickie.github.io/T3DS/#threads) | [![Thread actions on both 3DS screens](docs/screenshots/actions.png)](https://dappermickie.github.io/T3DS/#actions) |

**Usage** puts the report on the top screen. Tap a model or provider on the lower screen, or drag across the lower chart to [inspect an hour](https://dappermickie.github.io/T3DS/#inspect). Cost is an estimate based on token prices. Limits and reset times come from the provider.

| Cost | Tokens | Provider limits |
| :---: | :---: | :---: |
| [![Cost on both 3DS screens](docs/screenshots/cost.png)](https://dappermickie.github.io/T3DS/#cost) | [![Tokens on both 3DS screens](docs/screenshots/tokens.png)](https://dappermickie.github.io/T3DS/#tokens) | [![Provider limits on both 3DS screens](docs/screenshots/limits.png)](https://dappermickie.github.io/T3DS/#limits) |

<details>
<summary>Compose a message, attach files and manage a run</summary>

| New thread | Reply & dictation | Attachments |
| :---: | :---: | :---: |
| [![New thread on both 3DS screens](docs/screenshots/draft.png)](https://dappermickie.github.io/T3DS/#draft) | [![Reply & dictation on both 3DS screens](docs/screenshots/reply.png)](https://dappermickie.github.io/T3DS/#reply) | [![Attachments on both 3DS screens](docs/screenshots/attachments.png)](https://dappermickie.github.io/T3DS/#attachments) |

| Message queue | Approvals | Model & permissions |
| :---: | :---: | :---: |
| [![Message queue on both 3DS screens](docs/screenshots/queue.png)](https://dappermickie.github.io/T3DS/#queue) | [![Approvals on both 3DS screens](docs/screenshots/approvals.png)](https://dappermickie.github.io/T3DS/#approvals) | [![Model & permissions on both 3DS screens](docs/screenshots/model.png)](https://dappermickie.github.io/T3DS/#model) |

</details>

<details>
<summary>Review pull requests and work through issues</summary>

| Pull requests | Review a diff | PR checks |
| :---: | :---: | :---: |
| [![Pull requests on both 3DS screens](docs/screenshots/prs.png)](https://dappermickie.github.io/T3DS/#prs) | [![Review a diff on both 3DS screens](docs/screenshots/diff.png)](https://dappermickie.github.io/T3DS/#diff) | [![PR checks on both 3DS screens](docs/screenshots/checks.png)](https://dappermickie.github.io/T3DS/#checks) |

| Issues | Discussion | New issue |
| :---: | :---: | :---: |
| [![Issues on both 3DS screens](docs/screenshots/issues.png)](https://dappermickie.github.io/T3DS/#issues) | [![Discussion on both 3DS screens](docs/screenshots/discussion.png)](https://dappermickie.github.io/T3DS/#discussion) | [![New issue on both 3DS screens](docs/screenshots/newissue.png)](https://dappermickie.github.io/T3DS/#newissue) |

| Open a PR | Emoji reactions |
| :---: | :---: |
| [![Open a PR on both 3DS screens](docs/screenshots/newpr.png)](https://dappermickie.github.io/T3DS/#newpr) | [![Choose or remove a reaction](docs/screenshots/reactions.png)](https://dappermickie.github.io/T3DS/#reactions) |

</details>

<details>
<summary>Browse files, review changes and use a remote machine</summary>

| Workspace | File editor | Local changes |
| :---: | :---: | :---: |
| [![Workspace on both 3DS screens](docs/screenshots/workspace.png)](https://dappermickie.github.io/T3DS/#workspace) | [![File editor on both 3DS screens](docs/screenshots/editor.png)](https://dappermickie.github.io/T3DS/#editor) | [![Local changes on both 3DS screens](docs/screenshots/changes.png)](https://dappermickie.github.io/T3DS/#changes) |

| Commit files | Branches & worktrees | Live terminal |
| :---: | :---: | :---: |
| [![Commit files on both 3DS screens](docs/screenshots/commit.png)](https://dappermickie.github.io/T3DS/#commit) | [![Branches & worktrees on both 3DS screens](docs/screenshots/branches.png)](https://dappermickie.github.io/T3DS/#branches) | [![Live terminal on both 3DS screens](docs/screenshots/terminal.png)](https://dappermickie.github.io/T3DS/#terminal) |

| Browser preview | Device preview |
| :---: | :---: |
| [![Browser preview on both 3DS screens](docs/screenshots/browser.png)](https://dappermickie.github.io/T3DS/#browser) | [![Device preview on both 3DS screens](docs/screenshots/device.png)](https://dappermickie.github.io/T3DS/#device) |

</details>

<details>
<summary>Manage projects, workflows and environments</summary>

| Project settings | Workflows | Scheduled tasks |
| :---: | :---: | :---: |
| [![Project settings on both 3DS screens](docs/screenshots/manage.png)](https://dappermickie.github.io/T3DS/#manage) | [![Workflows on both 3DS screens](docs/screenshots/workflows.png)](https://dappermickie.github.io/T3DS/#workflows) | [![Scheduled tasks on both 3DS screens](docs/screenshots/schedule.png)](https://dappermickie.github.io/T3DS/#schedule) |

| Settings | Environments | Pair by QR |
| :---: | :---: | :---: |
| [![Settings on both 3DS screens](docs/screenshots/settings.png)](https://dappermickie.github.io/T3DS/#settings) | [![Environments on both 3DS screens](docs/screenshots/environments.png)](https://dappermickie.github.io/T3DS/#environments) | [![Pair by QR on both 3DS screens](docs/screenshots/pairing.png)](https://dappermickie.github.io/T3DS/#pairing) |

</details>

<details>
<summary>Inspect a usage chart</summary>

| Inspect an hour |
| :---: |
| [![Inspect an hour on both 3DS screens](docs/screenshots/inspect.png)](https://dappermickie.github.io/T3DS/#inspect) |

</details>

## Pair a computer

1. **On your computer**, start T3 Code and allow its HTTP server to listen on its Tailscale IPv4 address. Check the port and restrict access to trusted devices using the firewall and your tailnet policy. Open the pairing QR in T3 Code or run `t3 pair`.
2. **On the SD card**, put [T3DS.3dsx](https://github.com/DapperMickie/T3DS/releases/latest/download/T3DS.3dsx) in `/3ds/T3DS/`. The optional CIA uses the same configuration folder. When upgrading, keep your existing configuration and `node.state`.
3. **First tailnet registration only** — Put a one-use, non-ephemeral [Tailscale auth key](https://login.tailscale.com/admin/settings/keys) in `/3ds/T3DS/auth.key`. Check the system clock and launch T3DS. Remove `auth.key` once the console has joined and saved `node.state`.
4. **On the 3DS**, press **SELECT → Environments → X → Scan pairing QR**. With no saved machines, start at **Add environment**. Use **Enter a pairing code** if the camera cannot read the QR.
5. **Review the destination**. If the QR contains a hostname, LAN address or HTTPS URL, enter that same computer’s Tailscale IPv4 and direct T3 HTTP port. Check the name and address before choosing **Pair & switch**. If prompted, approve on the computer and choose **Check approval** on the handheld.

Save up to **eight environments**. Press **A** to switch, or **Right** on a saved machine to manage it. Scanning the same paired address and port again lets you replace its session. Forgetting a machine removes the local profile. Revoke its session on the host to disable access.

> **Keep the SD card private.** The T3 connection uses HTTP and WebSocket inside the encrypted tailnet. Credentials in `paired.cfg`, `node.state` and other private configuration files are stored unencrypted on the card. Avoid sharing these files, pairing links or screenshots of codes. FTP transfers expose their contents on the local network. Revoke a lost device in both T3 Code and Tailscale.

<details>
<summary>Existing SD profiles and permissions</summary>

T3DS still reads `direct.cfg` and `live.cfg` from `/3ds/T3DS/`. Keep one `NAME TAILSCALE_IPV4 PORT MCP_SESSION` line per machine in `direct.cfg`, using names without spaces. Keep one WebSocket session token per line in `live.cfg` in matching order. Both profile types share the eight-machine limit. The raw MCP inspector is under **Settings → Advanced** for MCP profiles.

Paired machines use T3’s mobile WebSocket calls. Direct profiles with a matching `live.cfg` session can use the same live lists and conversation stream. An MCP-only profile needs a manual list refresh and periodically checks an open conversation at the end of the chat. Feature availability depends on the host version and session permissions. Grant only the access you need.

| Capability | Session scopes |
| --- | --- |
| Read threads and provider limits | `orchestration:read` |
| Send messages and answer requests | `orchestration:operate` |
| Read usage reports | `diagnostics:read` |
| Change source control or reviews | `source-control:write` |
| Read and edit files | `filesystem:read` and `filesystem:write` |
| Read and control a shell | `terminal:read` and `terminal:operate` |
| Control remote previews | `preview:operate` |

If a previously working connection fails, check the 3DS clock, the host’s listening address and port, and session expiry. After moving the clock backwards, leave the app open briefly and press **Y** to reconnect before replacing the saved identity.

</details>

## Controls

| Button | Action |
| --- | --- |
| L / R | Cycle Projects, Threads, Usage, PRs and Issues. |
| D-pad up / down | Select a row. |
| A / B | Open or go back. Closing a conversation leaves the remote run active. |
| D-pad right / left | Open the selected project or thread’s actions, or return to its parent. |
| Circle Pad | Scroll the top screen vertically or page horizontally. |
| X / Y | Use the action shown on screen or refresh. X starts a thread or replies in chat. |
| SELECT | Open Settings, including Environments and progress message preferences. |
| ZL / ZR | Search threads or dictate in chat on New 3DS. In other views follow the on-screen shortcuts. |

In **Usage**, press left or right for Cost, Tokens or Limits. Up and down select a model or provider. **X** cycles 24 hours, 7 days, 30 days and 90 days, or toggles remaining and used quota. **A** inspects a bar. Move left or right through the chart and press **B** to leave inspection.

**In a conversation**, use **SELECT → Progress messages** to show the latest progress during a run, hide progress or keep it all. Tools have their own compact status line. It hides arguments and output, has no expandable history and disappears when work ends.

**For files and shells**, select a thread and press **Right → Files, Git & terminal**. Review the destination and changes before confirming. For attachments, put files in `/3ds/T3DS/attachments/` or select a workspace text file in the composer. A message can have up to eight attachments. SD images can be up to 10 MiB each and other SD files up to 50 MiB each.

### Control a browser on the host

Select a thread and press **Right → Browser previews**. Pick a server tab and choose **Watch live preview** or **Control on 3DS**. To start fresh, choose **Open URL on 3DS**. For a desktop-only tab, **Open a copy on 3DS** opens its address on the server. Sign-ins and unsaved form contents may differ.

[Try the interactive checklist](https://dappermickie.github.io/T3DS/#browser). The upper screen shows the page. Tap on its smaller copy below to click. Drag to scroll. **Release** gives up control and keeps watching. **B** exits and leaves the tab open. Inputs go to the host immediately while you have control.

| Browser control | Action |
| --- | --- |
| Circle Pad / A | Move the pointer and click. |
| D-pad | Scroll the page or choose a menu item. |
| X / ZL / ZR | Type in the selected field, backspace or press Enter. Touch buttons also work on original 3DS systems. |
| L / R / Y | Back, forward or reload. |
| SELECT | Switch between the 400 × 240 and 800 × 480 viewports. |
| URL | Enter another HTTP or HTTPS address. |

<details>
<summary>Optional voice dictation</summary>

Put a private `voice.cfg` in `/3ds/T3DS/` with the tailnet IPv4, TLS hostname, port, model, language and bearer token on one line. This example selects Dutch.

```text
100.64.0.10 server.example.ts.net 8448 Systran/faster-whisper-small nl YOUR_PRIVATE_TOKEN
```

Tap **Mic** in a thread or press **ZR** on New 3DS. Record up to 30 seconds. Press **A** or tap again to finish and upload audio to the configured HTTPS `/v1/audio/transcriptions` endpoint. **B** cancels before upload. Edit the transcription and confirm before sending it to the thread. The server needs a certificate trusted by ISRG Root X1 or X2. Audio is held in RAM on the 3DS. Server retention depends on your configuration.

</details>

## What to expect on hardware

The client targets T3’s orchestration protocol 2. Some operations can pause input while waiting for the host. If a send times out, check the thread before retrying.

- Browser control requires a compatible server tab and permission. Device screenshots remain view-only. The terminal shows a limited text history and accepts confirmed input.
- The editor works with complete text files up to 256 KiB. It checks for changes before saving, but another writer can still race the save.
- PR creation uses the host’s chosen base, title and description. Workflow and scheduled task views operate on existing runs and schedules. Some host features and advanced settings remain desktop-only.
- Simulator tests cover navigation, streaming, browser input and write confirmations. Live host checks used read-only requests. Physical-console checks still include camera, CIA launch, microphone, font rendering and performance on a real tailnet connection.

See the [mobile feature comparison](docs/mobile-parity.md) for the remaining gaps.

## Build from source

Use devkitPro devkitARM, libctru, the 3DS tools, and 3DS builds of wslay, Jansson, mbedTLS 2.28.8, libjpeg-turbo, libpng and zlib. The QR decoder is vendored in [third_party/quirc](third_party/quirc). Fetch the pinned [libts3ds archive](https://github.com/cadl/libts3ds/releases/tag/libts3ds-v0.1.0) in the repository root.

```sh
curl -fLO https://github.com/cadl/libts3ds/releases/download/libts3ds-v0.1.0/libts3ds-0.1.0-3ds.tar.gz
echo 'e76781447c3406c6a85025124534a1ec523cc5707af2d5ca4136baa4eb0e8621  libts3ds-0.1.0-3ds.tar.gz' | sha256sum -c -
tar xzf libts3ds-0.1.0-3ds.tar.gz
make all
make cia  # optional, requires makerom 0.19
```

The [client source](src/) includes [the application entry point](src/main.c). The build uses a checked-in [icon and emoji atlas](notices/ui-assets.md). See [the simulator guide](sim/README.md) for the desktop tests and WebAssembly build.

## License

[GNU AGPL v3](LICENSE). See [third-party notices](notices) and the [quirc license](third_party/quirc/LICENSE). This software is based in part on the work of the Independent JPEG Group. The CIA configuration was adapted from 3DSPokeTrader. The launcher icon uses T3 Code’s production artwork, copyright 2026 T3 Tools Inc., under the [MIT license](notices/t3-code.txt).

The interface uses [Tabler Icons, Google Noto Emoji and emoji-data](notices/ui-assets.md). T3DS is an independent project unaffiliated with Nintendo, T3 Code or Tailscale.
