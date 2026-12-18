# T3DS

A native Nintendo 3DS homebrew client for existing T3 Code threads. Join a tailnet directly from the handheld, switch between up to eight hosts and read the last eight messages in a thread. Optionally type prompts with the 3DS software keyboard.

**Experimental preview.** Both binaries cross-compile. The host bridge has been tested with a running T3 Code instance. Registration, keyboard input, delivery and display on real hardware still need testing. T3DS uses the unofficial [libts3ds](https://github.com/cadl/libts3ds) library. No nearby gateway is required. T3 and the coding agents run on the computers you connect to.

## Start a host

Install Python 3.10+, Tailscale and a T3 CLI with JSON support for thread list, show and send. Start T3 Code and open a project with an existing thread. Check that running `t3 thread list --json` in the project works. From the extracted release folder run

```sh
python bridge.py "/path/to/project" --name Desktop
```

If the CLI points to another installation, add `--base-dir "/path/to/t3-home"`. On Windows PowerShell a typical example is

```powershell
python bridge.py "D:\Projects\Example" --base-dir "$HOME\.t3" --name Desktop
```

Leave this running. It binds to the host's Tailscale IPv4 on TCP 7333. Allow the 3DS to reach that port in tailnet policy and the host firewall. Keep the port private. Run another bridge with a distinct name and port for another project on the same host. Use a unique name per project, since reusing a name reuses its access key.

The default is read-only. Add `--send` to allow anyone with the profile and network access to issue prompts and answer pending questions in this project. Agents retain their existing permissions. Use a restricted project and review permissions before enabling writes. Never share profiles. Stop the bridge and remove its named profile before restarting to rotate its key.

## Set up the SD card

1. Create `/3ds/T3DS/`. Copy T3DS.3dsx there for Homebrew Launcher, or install T3DS.cia on a homebrew-enabled system. The CIA uses title ID `000400000F3D5100`. Keep the configuration folder for either build.
2. Copy the private profile printed by the bridge to `/3ds/T3DS/hosts.cfg`. Append one line per additional host, up to eight. Use plain text without a BOM. Each line contains a short name, tailnet IPv4, port and generated access key separated by spaces.
3. Create a single-use, non-ephemeral [Tailscale auth key](https://login.tailscale.com/admin/settings/keys) with limited access. Put only that key in `/3ds/T3DS/auth.key`. Set the console clock correctly and connect to Wi-Fi.
4. Launch T3DS. Approve the device in your tailnet if required. After joining, verify that `node.state` was saved and remove `auth.key`. Protect the SD card. The state and profile files contain private credentials. Revoke a lost device in Tailscale and rotate its bridge keys.

## Controls

| Button | Action |
| --- | --- |
| L / R | Previous or next host |
| Up / Down | Select or scroll |
| Left / Right | Page through the list or messages |
| A / B | Open thread or return to list |
| Y | Reload from host |
| X | Compose and send in open thread |
| START | Exit |

The list shows up to 32 recent threads. The transcript is ASCII, limited to the last 12,000 characters. Refresh manually. Network operations block input and can take over a minute. If delivery is uncertain, check the thread before resending. This version has no terminal, diff viewer, approval controls or new-thread creation. It supports Tailscale SaaS IPv4 only.

## Build from source

Use devkitPro devkitARM, libctru, 3DS mbedTLS 2.28.8 and the 3DS tools on PATH. Fetch the pinned [libts3ds archive](https://github.com/cadl/libts3ds/releases/tag/libts3ds-v0.1.0) into the repository root.

```sh
curl -fLO https://github.com/cadl/libts3ds/releases/download/libts3ds-v0.1.0/libts3ds-0.1.0-3ds.tar.gz
echo 'e76781447c3406c6a85025124534a1ec523cc5707af2d5ca4136baa4eb0e8621  libts3ds-0.1.0-3ds.tar.gz' | sha256sum -c -
tar xzf libts3ds-0.1.0-3ds.tar.gz
make all
make cia  # optional, requires makerom 0.19
python -m unittest
```

## License

GNU AGPL v3. The CIA configuration was adapted from 3DSPokeTrader. See LICENSE and notices for licensing details. Built with devkitPro libctru, libts3ds, lwIP and Mbed TLS. Independent project, unaffiliated with Nintendo, T3 Code or Tailscale.
