# T3DS

T3DS is a native Nintendo 3DS homebrew client for T3 Code. Follow the conversation on the top screen and use the touchscreen to browse projects, start threads, and type or dictate a message.

| Browse projects and threads | Follow a conversation |
| :---: | :---: |
| ![Top screen with navigation hints and lower touchscreen with an expanded project and new-thread button](docs/screenshots/sidebar.png) | ![Top screen showing a conversation and lower touchscreen showing the selected thread, Stop, Mic and Send controls](docs/screenshots/thread.png) |

These previews use the client’s drawing code, sample data, and a substitute font. Each pair shows the 400 × 240 top screen and 320 × 240 touchscreen at their native resolutions. Text may look different on hardware.

## How it connects

The handheld joins your tailnet using [libts3ds](https://github.com/cadl/libts3ds). It connects directly to T3 Code using WebSocket RPC for the conversation and HTTP MCP for actions. Coding runs on the selected machine. No Python bridge is needed.

[Download T3DS v0.3.0](https://github.com/DapperMickie/T3DS/releases/tag/v0.3.0)

## Setup

1. Configure T3 Code to accept connections on its Tailscale IPv4. Check the actual server port. Limit access to trusted devices with your firewall and tailnet policy. This client expects HTTP inside the encrypted tailnet and a T3 server with MCP session support.
2. On each host, run the following PowerShell in a private folder with the T3 CLI available. Adjust the home directory and port as needed. The generated profile grants access across projects on that environment. Keep it private and use a trusted SD card transfer.

```powershell
$ip = (tailscale ip -4).Trim()
$key = t3 auth session issue --base-dir "$HOME\.t3" --subject mcp-client --scope orchestration:read --scope orchestration:operate --ttl 30d --label T3DS --token-only
if ($LASTEXITCODE -eq 0 -and $key) { "Desktop $ip 3773 $key" | Set-Content direct.cfg -Encoding ascii }
$live = t3 auth session issue --base-dir "$HOME\.t3" --scope orchestration:read --scope diagnostics:read --ttl 30d --label T3DS-live --token-only
if ($LASTEXITCODE -eq 0 -and $live) { $live | Set-Content live.cfg -Encoding ascii }
Remove-Variable key,live
```

3. Copy T3DS.3dsx, direct.cfg and live.cfg into /3ds/T3DS/ on the SD card. Alternatively install the CIA and use the same folder for configuration. Combine up to eight profiles, one line per device, with short names without spaces. Keep one read-only token per line in live.cfg in the same host order. Renew both after 30 days. Revoke lost credentials using T3 session management.
4. For first registration put a one-use, non-ephemeral [Tailscale key](https://login.tailscale.com/admin/settings/keys) in auth.key in that folder. After joining and saving node.state, remove auth.key. Protect the SD card. Upgrading from 0.1 keeps node.state and replaces hosts.cfg with direct.cfg.

## Controls

Switch the lower screen between **Projects**, **Threads**, and **Usage**. Your conversation stays on the upper screen.

- **Projects** shows expandable project folders.
- **Threads** groups each page of 100 recent threads across projects into Active, Working, Snoozed, and Settled. Tap a group to expand or collapse it. Use Older threads to page back.
- **Usage** shows host-reported token counts, estimated costs, and model totals for today or the last 7, 30, or 90 days in UTC. Tap Y to refresh. Existing installations need a new live.cfg token with both orchestration:read and diagnostics:read. Keep direct.cfg and node.state.

Drag the lower sidebar to browse. Tap a project to expand or collapse it, + to start a thread, or a thread to open it above. Tap the host name to switch machines. The D-pad navigates the sidebar. Circle Pad scrolls the conversation and L/R pages through it. X composes, Y refreshes or reconnects, SELECT toggles Tools and START exits. Tap Stop twice to interrupt.

Live mode subscribes to orchestration.subscribeThread and hides commentary. Without live.cfg the older MCP feed polls every six seconds and can include progress messages.

## Optional dictation

Put a private voice.cfg in /3ds/T3DS/ with one space-separated line containing the tailnet IPv4, TLS hostname, port, model, language and bearer token. For example, replace the placeholders in the following line with your own settings.

```
100.64.0.10 server.example.ts.net 8448 Systran/faster-whisper-small nl YOUR_PRIVATE_TOKEN
```

Tap Mic in an open thread. Speak for up to 30 seconds. A or a second tap finishes recording and uploads audio to the configured HTTPS /v1/audio/transcriptions endpoint. B cancels before upload. Edit the transcription and confirm to send to T3. The server needs a certificate trusted by ISRG Root X1 or X2. Keep the 3DS clock accurate. The profile stores a plaintext credential. Never publish it. Audio is held in RAM on the 3DS. Server retention depends on your configuration.

Tools displays the live MCP catalog. Select a tool to inspect its schema, then press A to enter JSON arguments. Confirm executes the request with the current credential. Review the arguments carefully, especially for destructive actions. Tool results replace the conversation until you back out.

## Preview limitations

This is a native subset of the mobile experience. Live mode requires orchestration protocol 2 and supports snapshots up to 4 MiB. There is no terminal emulator, rich diff viewer, attachment picker or dedicated approval UI. Advanced tools require JSON and depend on host permissions. The client handles fixed-length JSON responses under 1 MiB, displays up to 64 live messages or 40 polled items with 4096 characters each, and uses the system font with an ASCII fallback. Networking blocks input during requests. Check delivery before retrying. T3 connectivity was verified on a physical 3DS using the Homebrew Launcher build. The CIA and end-to-end voice transcription have not been independently verified.
## Connection troubleshooting

Keep the 3DS date and time accurate. Moving the clock backwards can cause a peer to reject new WireGuard handshakes. If the connection fails after correcting the clock, leave T3DS open briefly and press Y to retry before replacing the saved identity.

## Build from source

Use devkitPro devkitARM, libctru, 3DS wslay, 3DS Jansson, 3DS mbedTLS 2.28.8 and the 3DS tools on PATH. Fetch the pinned [libts3ds archive](https://github.com/cadl/libts3ds/releases/tag/libts3ds-v0.1.0) into the repository root.

```sh
curl -fLO https://github.com/cadl/libts3ds/releases/download/libts3ds-v0.1.0/libts3ds-0.1.0-3ds.tar.gz
echo 'e76781447c3406c6a85025124534a1ec523cc5707af2d5ca4136baa4eb0e8621  libts3ds-0.1.0-3ds.tar.gz' | sha256sum -c -
tar xzf libts3ds-0.1.0-3ds.tar.gz
make all
make cia  # optional, requires makerom 0.19

```

## License

GNU AGPL v3. The CIA configuration was adapted from 3DSPokeTrader. See LICENSE and notices for licensing details. Built with devkitPro libctru, libts3ds, lwIP and Mbed TLS. Independent project, unaffiliated with Nintendo, T3 Code or Tailscale.

The launcher icon uses T3 Codeâ€™s production artwork, copyright 2026 T3 Tools Inc. See the [MIT license](notices/t3-code.txt).
