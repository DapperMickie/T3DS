# Run the T3DS simulator

[Open the playable version](https://dappermickie.github.io/T3DS/#thread) or open [the single HTML file](../docs/index.html) locally in a modern browser. It contains the client, the sample data and a test font. It makes no requests to a T3 server. The examples menu resets the simulator and presses a sequence of buttons from [scenes.json](scenes.json).

Both the WebAssembly viewer and the desktop shell compile [the same client](../src/main.c) in `T3DS_SIM` mode. Drawing, hit testing, navigation, page transitions and confirmation flows use the app code. The simulated server, SD card, QR scan, voice transcript and preview images are fixtures. Some actions reset on refresh. No real command, credential, upload or account is involved.

## Controls

Click the handheld buttons, tap and drag the lower screen, or use the keyboard.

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
python3 sim/shell.py select a x a @pairing
```

The test suite includes large and malformed responses, synthetic pair links, a fragmented OAuth exchange, gzip handling, queued messages, runtime requests, action streams, workspace changes, device previews and 2,000 mixed button and stylus inputs.

## Browser build

From `sim/`, use Zig with the wasm32-wasi target, the source of Jansson 2.14 and the same redistributable font sheet as above. Supply the actual font license and attribution.

```sh
ZIG=/path/to/zig sh build-web.sh /path/to/jansson-2.14/src
python3 pack.py /path/to/inter/copyright
cp out/T3DS.html ../docs/index.html
```

The published build uses Inter Regular. The viewer needs WebAssembly and `DecompressionStream`. To add an example, give it a stable ID, display name and button sequence in `scenes.json`. For example, `down a right down3 a` opens the first conversation and its workspace. Use `tap224,220` for a lower-screen tap at native coordinates. A URL fragment such as `#limits` starts the corresponding example.
