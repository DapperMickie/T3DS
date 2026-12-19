# T3DS and T3 Code for mobile

T3DS 0.5 is a native remote client for the Nintendo 3DS. This comparison covers the main screens and actions in the mobile client at revision `3e44f729a7`. It describes what you can do on the handheld. Your server version, configured providers and permissions also affect what appears.

[Try the live thread demo](https://dappermickie.github.io/T3DS/#live) · [Try browser controls](https://dappermickie.github.io/T3DS/#browser) · [Setup and controls](../README.md)

## Threads and the inbox

| Area | On the 3DS | Limits |
| --- | --- | --- |
| Live sidebar | Projects and Threads follow the selected host. Active, Working, Snoozed and Settled update as runs and requests change. The focused row follows the thread between groups. | One environment at a time. Search results and open action sheets are snapshots. Lists refresh after a drag or sheet closes. An MCP-only profile needs manual list refresh. |
| Conversation | Stream replies, scroll back, load earlier messages, jump to the end and read the plan. Intermediate progress can be live-only, hidden or retained. | Text-oriented formatting. No full Markdown rendering, inline file, image or video viewer, embedded MCP apps, or read-aloud. A tool has one temporary, non-expandable line by design. |
| Composer | New threads, replies, model and permission settings, optional voice transcription, SD attachments and workspace text attachments. | No mobile command or skill picker, rich mentions, camera attachment capture or native share sheet. Dictation uses a configured transcription server. |
| Running work | Stop a run, answer approvals and questions, inspect the queue, reorder, edit, steer or remove queued messages. | Question responses use text and choices. Truncated or oversized queued messages cannot be edited on the console. No dedicated child-agent, background work or side-chat views. |
| Organization | Rename, fork, pin, mark unread, settle, archive, restore, snooze for an hour or a day and unsnooze. | No custom snooze time, custom arrangements, goal editor, guest sharing, prompt links or thread handoff between machines. |

## Remote work

| Area | On the 3DS | Limits |
| --- | --- | --- |
| Browser | Watch or control a server tab, navigate, click, scroll, type, select options, handle simple page dialogs, reload and resize. | Desktop-only tabs can open a separate server copy of an HTTP(S) address. Sign-in challenges, file pickers and desktop session state may require the host. No local browser runtime. |
| Devices | Discover and connect supported devices and refresh a screenshot about every two seconds. | View-only. No forwarding of touch, keyboard or device controls. |
| Files and terminal | Browse, search and edit complete text files up to 256 KiB. Open a shell, follow output, send a command, interrupt and close. | The terminal shows the last 4 KiB of plain text. No full-screen terminal emulation or rich binary file viewer. |
| Git, PRs and issues | Inspect diffs and checks, stage a selection for a commit, pull, push, switch branches, create worktrees, review changes, open issues and PRs, comment and react. | New PRs use the host’s generated base, title and description. Long lists and diffs are paged. Boards use explicit refresh. |
| Usage and schedules | Cost, Tokens and Limits reports. Inspect, answer, resume or cancel existing workflows. Pause, enable or edit existing schedules. | Report availability depends on the provider. No workflow builder or schedule creation. Webhook details are read-only. |
| Environments | Pair by QR or code, keep up to eight profiles, switch hosts and manage projects. The console joins Tailscale directly. | Foreground operation only. No phone push notifications, cloud sign-in flow, full account or provider administration, or mobile keyboard and theme settings. |

The [simulator](../sim/README.md) uses sample data. Its browser never navigates the network. On real hardware, a browser action or terminal command runs on the chosen computer. Keep private profiles off shared SD cards.
