"""Embed a simulator module, a redistributable test sheet, and their notices."""
from base64 import b64encode
from gzip import compress
from pathlib import Path
import sys
import json

root = Path(__file__).resolve().parent
out = root / "out"
if len(sys.argv) != 2:
    raise SystemExit("Pass the license and attribution for the preview font")
page = (root / "preview.html").read_text(encoding="utf-8")
if (root.parent / "assets/ui.bin").read_bytes() not in (out / "t3ds.wasm").read_bytes():
    raise SystemExit("Stale UI atlas in t3ds.wasm. Run build-web.sh again before packing.")
scenes = json.loads((root / "scenes.json").read_text(encoding="utf-8"))
page = page.replace("{{SCENES}}", json.dumps(scenes))
for tag, name in (("{{WASM}}", "t3ds.wasm"), ("{{FONT}}", "font.bin")):
    data = compress((out / name).read_bytes(), mtime=0)
    page = page.replace(tag, b64encode(data).decode())
notices = ["T3DS. Source and license in the accompanying repository.",
           "https://github.com/DapperMickie/T3DS", "AGPL-3.0",
           (root.parent / "notices/jansson.txt").read_text(encoding="utf-8"),
           *((root.parent / "third_party" / name).read_text(encoding="utf-8") for name in
             ["md4c/LICENSE.md", "libvterm/LICENSE"]),
           (root.parent / "third_party/qrcodegen/qrcodegen.h").read_text(encoding="utf-8").split("#pragma once")[0],
           *((root.parent / "notices" / name).read_text(encoding="utf-8") for name in
             ["ui-assets.md", "tabler.txt", "emoji-data.txt", "Apache-2.0.txt"]),
           Path(sys.argv[1]).read_text(encoding="utf-8")]
credits = "\n".join(line.rstrip() for block in notices for line in block.splitlines())
page = page.replace("{{NOTICES}}", credits.replace("--", "- -"))
(out / "T3DS.html").write_bytes(page.encode("utf-8"))
