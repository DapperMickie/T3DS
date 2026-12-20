# Run the T3DS simulator

[Open the playable version](https://dappermickie.github.io/T3DS/#live) or open [the single HTML file](../docs/index.html) locally in a modern browser. It contains the client, the sample data and a test font. It makes no requests to a T3 server. The examples menu resets the simulator and presses a sequence of buttons from [scenes.json](scenes.json).

Both the WebAssembly viewer and the desktop shell compile [the same client](../src/main.c) in `T3DS_SIM` mode. Drawing, hit testing, navigation, page transitions and confirmation flows use the app code. The simulated server, SD card, QR scan, voice transcript and preview images are fixtures. Some actions reset on refresh. No real command, credential, upload or account is involved.

## Controls

Click the handheld buttons, tap and drag the lower screen, or use the keyboard.

Try [PC starts a run](https://dappermickie.github.io/T3DS/#live). Watch the selected thread move to Working, show one running command and stream a reply. The simulator feeds incremental events into the shell and conversation subscriptions. **Replay** starts the sequence again.

Try [Streaming reply](https://dappermickie.github.io/T3DS/#stream). Press W while the answer arrives and tap the down arrow beside Reply to catch up.

Try [Pair by QR](https://dappermickie.github.io/T3DS/#pairing). This opens a simulated viewfinder. Press **A** or click **Scan QR** to review a sample pairing, or press **B** to cancel. In [Take a photo](https://dappermickie.github.io/T3DS/#camera), press **A**, **B**, **A**, **A** to capture, retake and attach the sample. The demo never requests webcam access.

In [Terminal keyboard](https://dappermickie.github.io/T3DS/#keys), use **T** to zoom, **Y** to show function keys, **X** to paste and **B** to put the keyboard away. The demo has no shell process.

Try [Preview shortcuts](https://dappermickie.github.io/T3DS/#previews). Press **A** to open **Emulator previews**. Press **B**, **Up**, **A** to switch to **Browser previews**. Both appear directly in thread actions. [Control an emulator](https://dappermickie.github.io/T3DS/#touch) uses a sample Android display. Pointer events stay in the local simulator.

In [Control a browser](https://dappermickie.github.io/T3DS/#browser), tap the second checklist row on the lower screen. The upper screen updates as you check off items. Drag upward to the notes field and press X to type. The sample page is part of the simulator. Entering a URL never contacts a website.

| Keyboard | Action |
| --- | --- |
| Q / E | Previous / next tab |
| Arrows | D-pad |
| A / B or Enter / Escape | Open / back |
| X / Y | Context action / refresh |
| W / S, Page Up / Page Down | Scroll or page the top screen |
| F / V | ZL / ZR |
| T in the browser, Tab in the desktop shell | Settings |

## Desktop tests

Use a C11 compiler, Make, Jansson and zlib development headers, Python 3 and Pillow. The interactive desktop shell also uses Tk. For example, from the repository root on Linux or WSL with the dependencies installed, run

```sh
python3 sim/font.py /path/to/Inter-Regular.otf
make -C sim test
python3 sim/shell.py
```

On Windows, build the executable with WSL and run the Python scripts from Windows. The shell automatically launches the WSL executable. With no font argument, `font.py` tries common local fonts. Keep proprietary font sheets out of builds you distribute.

For a reproducible walkthrough, pass one argument per button press or touch. An argument beginning with `@` saves the current two screens in `sim/out/`.

```sh
python3 sim/shell.py @sidebar down a @thread r r @cost right @tokens right @limits
python3 sim/shell.py 'tap 190 18' a down down a a @diff
python3 sim/shell.py select a x a @viewfinder a @pairing
python3 sim/shell.py right a down a down down down a @preview a @retake
python3 sim/shell.py down a right down down down down down down @previews a @emulators
python3 sim/shell.py down a inbox right down down down down down down down a @organize
python3 sim/shell.py down a stream chunk chunk chunk @stream
python3 sim/shell.py r down down a sidebar chunk chunk chunk chunk chunk chunk chunk chunk @live
python3 sim/shell.py l a down down down down a @reactions
```

The test suite includes large and malformed responses, synthetic pair links, a fragmented OAuth exchange, gzip handling, queued messages, runtime requests, action streams, workspace changes, device controls and 2,000 mixed button and stylus inputs. It also checks the shutter release gate, QR rendering and decoding, Markdown, MP3 decoding, terminal emulation, handoffs, notification privacy, account permissions and edits to tasks and workflow files. The `inbox` command loads a static shell snapshot for organization controls. The `sidebar` command starts the live update example.

Run `make -C sim test-wire` from the root to exercise the native WebSocket and image decoders with a local in-memory transport. Install development headers and libraries for wslay, mbedTLS 2.x, libjpeg and libpng in addition to the desktop dependencies. The checks cover fragmented handshakes, frame acknowledgements, JPEG and PNG decoding, remote input and permission changes.

[The camera test](camera-wire.c) runs the native capture worker on a separate thread. A [simulated camera service](camera-service.h) supplies changing 640 × 480 frames. It stalls the second frame, interrupts a partial transfer and delivers 128 frames while the UI is paused. The test checks that the worker restarts capture, displays the latest complete frame and offers an in-place retry after repeated failures.

The test also holds the button that opened the camera, displays a QR code and queues a different frame before a fresh shutter press. It checks which frame quirc decodes, touch cancellation, photo retakes, JPEG color and cleanup. The actual sensor, exposure and display timing still need hardware testing.

## Browser build

From `sim/`, use Zig with the wasm32-wasi target, the source of Jansson 2.14 and the same redistributable font sheet as above. Supply the actual font license and attribution.

```sh
ZIG=/path/to/zig sh build-web.sh /path/to/jansson-2.14/src
python3 pack.py /path/to/inter/copyright
cp out/T3DS.html ../docs/index.html
cd ..
node sim/check-demo.mjs
```

The packer verifies the compiled UI atlas against `assets/ui.bin`. The Node check loads the packed WebAssembly, walks every example and verifies both displays, streaming, browser input, terminal zoom, the camera shutter and retakes. The published build uses Inter Regular. The viewer needs WebAssembly and `DecompressionStream`. To add an example, give it a stable ID, display name and button sequence in `scenes.json`. For example, `down a right down3 a` opens the first conversation and its workspace. Use `tap224,220` for a lower-screen tap at native coordinates. A URL fragment such as `#limits` starts the corresponding example.
