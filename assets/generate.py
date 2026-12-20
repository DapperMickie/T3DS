"""Rebuild the redistributable glyph atlas. Normal builds use ui.bin directly.

Run with Pillow and resvg-py 0.5.0. Arguments are the @tabler/icons-react-native
3.44.0 package folder and a folder holding emoji.json and sheet_google_16_clean.png
from iamcal/emoji-data e77759c296ed37beb0dbd63908b43d8619509c6d (see notices).
"""
import argparse
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import re
from struct import pack, pack_into
from xml.etree import ElementTree as ET

from PIL import Image
from resvg_py import svg_to_bytes


OUT = Path(__file__).parent
# Mobile's AppSymbol.android.tsx mappings. A couple of keys on the browser
# keyboard use the same Tabler package with handheld-specific symbols.
ICONS = """Settings Refresh Microphone Dots Plus ChevronLeft ChevronRight ChevronUp ChevronDown
PlayerStopFilled ShieldQuestion MessageCircleQuestion Message MessagePlus MessageDots
GitBranch GitMerge GitCommit GitPullRequest GitPullRequestClosed GitPullRequestDraft
CircleDot CircleCheck CircleX CircleDashed AlertCircle Clock Moon Eye EyeOff
Search Filter MoodPlus ChartBar Server DeviceDesktop DeviceMobile World Qrcode
FileText FileDiff Folder FolderPlus FolderOpen Code Edit Pin Archive CalendarClock
Sitemap ListNumbers AdjustmentsHorizontal Robot Plug Link Photo Terminal2 ArrowUp
Keyboard Backspace CornerDownLeft ArrowLeft ArrowRight ArrowDown Check X Trash ArrowsLeftRight
Camera Tag Users Lock Copy Pencil Send Paperclip
Target Volume PlayerPlay PlayerPause BellRinging Palette Brain Bolt Tool Mail Share
Network UserCircle UserCheck UserPlus UserX ExternalLink ArrowBackUp ArrowForwardUp
Apps Database InfoCircle LayoutSidebar Alarm Headphones ArrowsDiagonal2 LetterSpacing
TextIncrease TextDecrease Clipboard PlusMinus""".split()


def read_verified(path, digest):
    data = path.read_bytes()
    if sha256(data).hexdigest() != digest:
        raise ValueError(f"Different upstream file: {path}")
    return data


def make_icons(tabler):
    if json.loads((tabler / "package.json").read_bytes())["version"] != "3.44.0":
        raise ValueError("Expected @tabler/icons-react-native 3.44.0")
    pixels = bytearray()
    for icon in ICONS:
        path = tabler / "dist" / "esm" / "icons" / f"Icon{icon}.mjs"
        code = path.read_text(encoding="utf-8")
        nodes = json.loads(code[code.index("[["):code.rindex("]]") + 2])
        filled = 'Component("filled"' in code
        svg = ET.Element("svg", {
            "xmlns": "http://www.w3.org/2000/svg", "viewBox": "0 0 24 24",
            "stroke-width": "2", "stroke-linecap": "round", "stroke-linejoin": "round",
            "fill": "white" if filled else "none", "stroke": "none" if filled else "white",
        })
        for tag, attrs in nodes:
            attrs.pop("key", None)
            ET.SubElement(svg, tag, {k: str(v) for k, v in attrs.items()})
        for size in (16, 20):
            png = svg_to_bytes(svg_string=ET.tostring(svg, encoding="unicode"), width=size, height=size)
            mask = Image.open(BytesIO(png)).getchannel("A")
            assert mask.getbbox() and mask.size == (size, size)
            pixels.extend(mask.tobytes())
    return pixels


def make_emoji(source):
    definitions = json.loads(read_verified(source / "emoji.json",
        "8736d721991e48c41c57acc46b65e5d32258a45e4bcdebcc6012f420f81e775d"))
    image = Image.open(BytesIO(read_verified(source / "sheet_google_16_clean.png",
        "634ca1698c425409aea63576859291dd20acdd5789c59d643b90c8d4e312b3ff"))).convert("RGBA")
    pixels = image.load()
    tiles, aliases = {}, {}
    for entry in definitions:
        for glyph in [entry, *entry.get("skin_variations", {}).values()]:
            if not glyph["has_img_google"]:
                continue
            sequence = "".join(chr(int(c, 16)) for c in glyph["unified"].split("-") if c != "FE0F")
            key = sequence.encode("utf-8")
            assert key not in tiles and len(key) < 48
            x, y = glyph["sheet_x"] * 18 + 1, glyph["sheet_y"] * 18 + 1
            tile = bytearray()
            for row in range(y, y + 16):
                for col in range(x, x + 16):
                    r, g, b, a = pixels[col, row]
                    # Little-endian RGBA4444, zero transparent pixels for reproducible compression.
                    rgba = (r // 16 << 12) | (g // 16 << 8) | (b // 16 << 4) | (a // 16)
                    tile.extend(pack("<H", rgba if a >= 16 else 0))
            assert any(tile), key
            tiles[key] = tile
            for name in glyph.get("short_names", []):
                aliases[name.encode("ascii")] = key
    aliases.update({b"hooray": aliases[b"tada"], b"thumbs-up": aliases[b"+1"], b"thumbs-down": aliases[b"-1"]})
    return tiles, aliases


def build(tabler, source):
    icons = make_icons(tabler)
    tiles, aliases = make_emoji(source)
    numbers = {key: i for i, key in enumerate(sorted(tiles))}
    # Four u32s followed by sorted u32 offsets into two NUL-terminated
    # dictionaries, RGBA4444 emoji and two monochrome masks per mobile icon.
    data = bytearray(16 + 4 * (len(tiles) + len(aliases)))
    offset = 16
    for key in [*numbers, *sorted(aliases)]:
        pack_into("<I", data, offset, len(data))
        offset += 4
        data.extend(key + b"\0")
        if key in aliases:
            data.extend(pack("<H", numbers[aliases[key]]))
    while len(data) % 4:
        data.append(0)
    pack_into("<4I", data, 0, len(tiles), len(aliases), len(data), len(data) + len(tiles) * 512)
    for key in numbers:
        data.extend(tiles[key])
    data.extend(icons)
    (OUT / "ui.bin").write_bytes(data)
    names = [re.sub(r"(?<!^)([A-Z])", r"_\1", name).upper() for name in ICONS]
    enum = "/* Generated by assets/generate.py. Order matches ui.bin. */\nenum {\n"
    enum += "".join(f"    IC_{name},\n" for name in names) + "    IC_COUNT\n};\n"
    (OUT / "icons.inc").write_bytes(enum.encode())
    print(f"{len(icons) // 656} icons, {len(tiles)} emoji, {len(aliases)} aliases, {len(data)} bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tabler", type=Path)
    parser.add_argument("emoji", type=Path)
    args = parser.parse_args()
    build(args.tabler, args.emoji)
