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
scenes = json.loads((root / "scenes.json").read_text(encoding="utf-8"))
page = page.replace("{{SCENES}}", json.dumps(scenes))
for tag, name in (("{{WASM}}", "t3ds.wasm"), ("{{FONT}}", "font.bin")):
    data = compress((out / name).read_bytes(), mtime=0)
    page = page.replace(tag, b64encode(data).decode())
notices = ["T3DS. Source and license in the accompanying repository.",
           "https://github.com/DapperMickie/T3DS", "AGPL-3.0",
           (root.parent / "notices/jansson.txt").read_text(encoding="utf-8"),
           *((root.parent / "notices" / name).read_text(encoding="utf-8") for name in
             ["ui-assets.md", "tabler.txt", "emoji-data.txt", "Apache-2.0.txt"]),
           Path(sys.argv[1]).read_text(encoding="utf-8")]
page = page.replace("{{NOTICES}}", "\n".join(notices).replace("--", "- -"))
(out / "T3DS.html").write_bytes(page.encode("utf-8"))
