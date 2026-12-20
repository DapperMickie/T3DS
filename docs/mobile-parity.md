# T3DS and T3 Code for mobile

T3DS 0.6.1 is a native remote client for Nintendo 3DS. This comparison uses T3 Code’s mobile UI and server contracts at revision `3e44f729a7`. The console joins Tailscale directly. Tasks, tools, browsers, emulators and terminals run on the chosen computer. Feature availability depends on the host version, permissions and installed services.

[Try the two-screen demo](https://dappermickie.github.io/T3DS/#live) · [Install and pair](../README.md#pair-a-computer) · [Controls](../README.md#controls)

## Threads and messages

| Area | On the 3DS | Limits |
| --- | --- | --- |
| [Live inbox](https://dappermickie.github.io/T3DS/#live) | Projects and Threads follow the selected host. Active, Working, Snoozed and Settled update as runs and requests change. Focus follows a thread moving between groups. | One environment at a time. Search and action sheets use snapshots. Updates wait for a drag or sheet to finish. MCP-only profiles need manual list refresh. |
| [Organization](https://dappermickie.github.io/T3DS/#arrange) | Rename, fork, pin, mark unread, settle, archive, restore, snooze by duration or UTC time, change groups and tags. | Move up, down or to the top within the active or pinned list. Reordering requires a live shell snapshot. |
| [Conversation](https://dappermickie.github.io/T3DS/#rich) | Stream replies, scroll back, load earlier messages, jump to the end and read the plan. Render Markdown, code, lists, tables, links, emoji and image thumbnails. | Progress can be live-only, hidden or retained. The current tool gets one temporary line without arguments, output or an expand button. Wide tables and long code wrap to the screen. |
| [Message reader](https://dappermickie.github.io/T3DS/#reader) | Quote or read a message, inspect its source, view attachments, follow links and open published HTML or app resources in the host browser. Review available MCP tool actions and inputs. | Native viewers handle supported JPEG, PNG, MP3 and text. Other formats rely on the host browser. Embedded apps requiring a complete WebView message bridge, local browser APIs or native video can need the original client. |
| [Composer](https://dappermickie.github.io/T3DS/#insert) | Select model, mode, permissions and delivery. Find skills, commands, workspace files and models. Add paragraphs, undo an edit or import text from a prompt link or QR. | Pickers use host data and the 3DS software keyboard. Prompt review imports text only. There is no system-wide mobile share sheet. |
| [Camera and files](https://dappermickie.github.io/T3DS/#camera) | Preview a shot on the top screen, take a photo, retake or attach it. Add files from the SD card or workspace text. | At most eight attachments. The 640 × 480 camera photo stays in the draft until you send. SD limits are 10 MiB per image and 50 MiB per other file. |
| [Run controls](https://dappermickie.github.io/T3DS/#queue) | Stop a run, answer approvals and questions, inspect the queue, reorder, edit, steer or remove queued messages. | Questions use choices and text. Oversized or truncated queued content is protected from incomplete edits. |
| [Goals, agents and sharing](https://dappermickie.github.io/T3DS/#hub) | Manage a goal, start and merge side chats, open agent conversations, follow up, choose when the parent wakes, stop agents and inspect background activity. Create or close guest links and review guest messages. | The host must expose the relevant actions. Background work can be inspected only while the host reports it. Keep guest links private. |
| [Handoff](https://dappermickie.github.io/T3DS/#handoff) | Choose a destination computer and project, cancel a handoff or adopt transferred work. | The source host must already be linked to the destination. Saving two handheld profiles alone does not link their hosts. |

## Remote work

| Area | On the 3DS | Limits |
| --- | --- | --- |
| [Browser](https://dappermickie.github.io/T3DS/#browser) | Watch a server tab or take control. Navigate, click, scroll, type, select options, handle simple page dialogs, reload and resize. | Desktop-only tabs can open a separate server copy of an HTTP(S) address. Sign-in challenges, file pickers and desktop session state may require the host. |
| [Emulator previews](https://dappermickie.github.io/T3DS/#emulators) | Press **Right → Emulator previews** on a thread to discover Android emulators or iOS simulators. Watch screenshots or send touch, drag, text and navigation keys. Rotate, change appearance, shake or open a URL. | The host needs a compatible device service. Images refresh periodically, with a faster refresh during control. One touch point. iOS text uses US key positions. |
| [Terminal](https://dappermickie.github.io/T3DS/#keys) | Attach to a live shell, use a VT grid with colors, cursor movement and alternate screen, zoom, pan and scroll back. Type directly or review a command. | One focused shell. Up to 240 × 100 cells and 600 history lines within 1.5 MiB. Font coverage is limited. Resizing changes the shared terminal. |
| [Files and Git](https://dappermickie.github.io/T3DS/#workspace) | Browse, search and edit text. Inspect changes, select files, commit, pull, push, compare or switch branches and create worktrees. | Line editor for complete text files up to 256 KiB. Checks before saving reduce conflicts but cannot make a simultaneous edit atomic. |
| [PRs and issues](https://dappermickie.github.io/T3DS/#prs) | Read discussions, diffs and checks. Open issues and PRs, comment, review, edit and react. | The host generates a new PR’s base, title and description. Long lists and diffs are paged. Boards use explicit refresh. |
| [Workflows](https://dappermickie.github.io/T3DS/#definitions) | Inspect runs, answer questions, resume or cancel and edit workflow definitions. Multiple-file definitions allow file creation and deletion. | Definitions use the text editor. No graphical workflow canvas. |
| [Scheduled tasks](https://dappermickie.github.io/T3DS/#newtask) | Create, duplicate, run, edit, pause or delete tasks. Configure prompts, workspace, model, timing, webhook filters and signatures. Inspect deliveries and rotate webhook credentials. | New tasks start paused by default. Check the displayed schedule and destination. Treat endpoints and signing material as private. |

## Device and account features

| Area | On the 3DS | Limits |
| --- | --- | --- |
| [Pairing](https://dappermickie.github.io/T3DS/#pairing) | Save up to eight environments. Open a live viewfinder, aim and press A or R or tap Scan QR. Review the destination, name and permission level before pairing. A code can be entered manually. | T3DS uses the host’s tailnet IPv4 address and direct HTTP port. The SD card stores session credentials unencrypted. |
| [Notifications](https://dappermickie.github.io/T3DS/#alerts) | Receive live activity, jump to the relevant thread, see recent changes on reconnect and optionally post redacted HOME notices. | The console cannot receive new notices while the app is closed or suspended. Catch-up uses the latest thread states and can miss intermediate changes. The in-memory inbox holds 32 entries. |
| [Speech](https://dappermickie.github.io/T3DS/#voices) | Read messages and text attachments aloud. Select provider, model, voice, language, speed and whether to include code. Manage local model downloads. Dictate using a configured transcription service. | Requires host speech support, appropriate permission and DSP firmware. The default uses host-local synthesis. Cloud passages require confirmation and can incur charges. Dictation has separate configuration. |
| [Host & accounts](https://dappermickie.github.io/T3DS/#account) | Inspect permissions, resources, providers, MCP sign-ins, settings and connected clients. Manage sessions, device approvals, invitations and selected host preferences when granted access. | Standard pairing omits provider management, host-setting writes and client administration. Sign-in challenges may need a second browser. Proprietary cloud account flows and some advanced provider configuration remain on the host. |
| [Preferences](https://dappermickie.github.io/T3DS/#theme) | Four themes, startup tab, progress, keyboard predictions, multiline entry, follow-up delivery, quick-send review, speech and alerts. | Preferences are local to the handheld. The console uses its system font and input methods. |
| [Usage](https://dappermickie.github.io/T3DS/#cost) | Cost, Tokens and Limits reports on the upper screen with model, provider, time range and chart controls below. | Cost is estimated. Missing prices and provider limits depend on host support. |

## Verification

The [simulator](../sim/README.md) runs the client’s navigation and drawing code against sample data. Its camera, microphone, system notifications, host services and remote displays are simulated. The offline checks exercise framing, decoding, input handling, authorization failures and confirmation flows. Read-only host checks cover connectivity and data loading. They do not establish that physical capture, sound, HOME notices or every remote write will succeed on a particular installation.
