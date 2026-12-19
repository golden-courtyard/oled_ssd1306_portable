#!/usr/bin/env python3
"""Convert the Jiangxie Keji OLED-V2.0 GB2312 font data to UTF-8 font data.

The source project is read-only.  This script parses OLED_Data.c decoded as
GB2312, converts every ChineseCell_t Index string to UTF-8 (char Index[5],
which fits 3-byte Chinese / full-width punctuation plus NUL), keeps the
bitmap bytes untouched and writes a UTF-8 C source file for the ESP-IDF
component.

Usage:
    python tools/convert_fonts.py --src <path to upstream OLED_Data.c>
    python tools/convert_fonts.py --src <path to upstream OLED_Data.c> --out <path to oled_font_data.c>

The upstream OLED_Data.c can be obtained from the original Jiangxie Keji
OLED-V2.0 GB2312 release.  It is intentionally not bundled in this repository;
the generated output is committed under components/oled_ssd1306/fonts/.
"""
from __future__ import annotations

import argparse
import hashlib
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
DEFAULT_OUT = REPO_ROOT / "components" / "oled_ssd1306" / "fonts" / "oled_font_data.c"

# Sanity table: character -> (GB2312 bytes, UTF-8 bytes).  This proves that the
# GB2312 -> UTF-8 conversion is correct for the sample used by the demo.
EXPECTED_MAPPINGS = {
    "，": ("A3 AC", "EF BC 8C"),
    "。": ("A1 A3", "E3 80 82"),
    "你": ("C4 E3", "E4 BD A0"),
    "好": ("BA C3", "E5 A5 BD"),
    "世": ("CA C0", "E4 B8 96"),
    "界": ("BD E7", "E7 95 8C"),
}


def hex_bytes(data: bytes) -> str:
    return " ".join(f"{b:02X}" for b in data)


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def extract_byte_array(text: str, pattern: str, expected_count: int, name: str) -> list[int]:
    m = re.search(pattern, text, flags=re.S)
    if not m:
        raise ValueError(f"array {name} not found in source")
    body = strip_comments(m.group(1))
    values = [int(tok, 16) for tok in re.findall(r"0[xX][0-9A-Fa-f]+", body)]
    if any(v < 0 or v > 0xFF for v in values):
        raise ValueError(f"array {name} contains a value outside 0..0xFF")
    if len(values) != expected_count:
        raise ValueError(f"array {name}: expected {expected_count} bytes, got {len(values)}")
    return values


def parse_chinese_cells(text: str) -> list[dict]:
    marker = "const ChineseCell_t OLED_CF16x16[] = {"
    start = text.find(marker)
    if start < 0:
        raise ValueError("OLED_CF16x16 array not found in source")
    end = text.find("};", start)
    if end < 0:
        raise ValueError("end of OLED_CF16x16 array not found")
    body = text[start + len(marker) : end]

    cells: list[dict] = []
    current: dict | None = None
    i = 0
    n = len(body)
    while i < n:
        c = body[i]
        if c == "/" and i + 1 < n and body[i + 1] == "*":
            j = body.find("*/", i + 2)
            i = n if j < 0 else j + 2
            continue
        if c == "/" and i + 1 < n and body[i + 1] == "/":
            j = body.find("\n", i + 2)
            i = n if j < 0 else j + 1
            continue
        if c == '"':
            j = i + 1
            chars: list[str] = []
            while j < n and body[j] != '"':
                if body[j] == "\\" and j + 1 < n:
                    chars.append(body[j + 1])
                    j += 2
                else:
                    chars.append(body[j])
                    j += 1
            if j >= n:
                raise ValueError("unterminated string in Chinese cell table")
            i = j + 1
            if current is not None:
                cells.append(current)
            current = {"index": "".join(chars), "data": []}
            continue
        if c == "0" and i + 1 < n and body[i + 1] in "xX":
            j = i + 2
            while j < n and body[j] in "0123456789abcdefABCDEF":
                j += 1
            value = int(body[i:j], 16)
            if current is None:
                raise ValueError("bitmap byte before first index string")
            current["data"].append(value)
            i = j
            continue
        i += 1
    if current is not None:
        cells.append(current)

    if not cells:
        raise ValueError("no Chinese cells parsed")
    for cell in cells:
        if len(cell["data"]) != 32:
            raise ValueError(f"cell {cell['index']!r}: expected 32 bitmap bytes, got {len(cell['data'])}")
        if len(cell["index"]) > 1:
            raise ValueError(f"cell index {cell['index']!r} contains more than one character")
        raw = cell["index"].encode("utf-8")
        if len(raw) > 4:
            raise ValueError(f"cell index {cell['index']!r} needs {len(raw)} UTF-8 bytes (Index[5] holds at most 4)")
        cell["utf8"] = raw
    return cells


def format_bytes(values: list[int], per_line: int, indent: str) -> str:
    lines = []
    for i in range(0, len(values), per_line):
        chunk = values[i : i + per_line]
        lines.append(indent + ",".join(f"0x{v:02X}" for v in chunk) + ",")
    return "\n".join(lines)


def format_row(values: list[int], indent: str) -> str:
    return indent + "{ " + ", ".join(f"0x{v:02X}" for v in values) + " },"


def generate(src: pathlib.Path, out: pathlib.Path) -> None:
    if not src.is_file():
        raise FileNotFoundError(f"upstream OLED_Data.c not found: {src}")
    raw = src.read_bytes()
    try:
        text = raw.decode("gb2312")
        source_encoding = "gb2312"
    except UnicodeDecodeError:
        text = raw.decode("gb18030")
        source_encoding = "gb18030 (fallback)"

    ascii_8x16 = extract_byte_array(
        text,
        r"const\s+uint8_t\s+OLED_F8x16\s*\[\s*\]\s*\[16\s*\]\s*=\s*\{(.*?)\};",
        95 * 16,
        "OLED_F8x16",
    )
    ascii_6x8 = extract_byte_array(
        text,
        r"const\s+uint8_t\s+OLED_F6x8\s*\[\s*\]\s*\[6\s*\]\s*=\s*\{(.*?)\};",
        95 * 6,
        "OLED_F6x8",
    )
    diode = extract_byte_array(
        text,
        r"const\s+uint8_t\s+Diode\s*\[\s*\]\s*=\s*\{(.*?)\};",
        32,
        "Diode",
    )
    cells = parse_chinese_cells(text)

    if cells[-1]["index"] != "":
        raise ValueError("last Chinese cell must have an empty index (fallback glyph)")
    real_cells = cells[:-1]
    if not real_cells:
        raise ValueError("no real Chinese glyphs found")

    found = {c["index"] for c in real_cells}
    for ch, (gb_expected, utf8_expected) in EXPECTED_MAPPINGS.items():
        if ch not in found:
            raise ValueError(f"expected glyph {ch!r} missing from font table")
        gb_actual = hex_bytes(ch.encode("gb2312"))
        utf8_actual = hex_bytes(ch.encode("utf-8"))
        if gb_actual != gb_expected or utf8_actual != utf8_expected:
            raise ValueError(
                f"encoding mismatch for {ch!r}: gb2312 {gb_actual} (want {gb_expected}), "
                f"utf-8 {utf8_actual} (want {utf8_expected})"
            )

    sample = "Hello,世界。"
    for ch in sample:
        if ord(ch) > 0x7F and ch not in found:
            raise ValueError(f"sample {sample!r}: glyph {ch!r} not found in converted table")

    lines: list[str] = []
    lines.append("/**")
    lines.append(" * @file oled_font_data.c")
    lines.append(" * @brief UTF-8 font data generated from the original GB2312 OLED_Data.c.")
    lines.append(" *")
    lines.append(" * Original font/image data: (c) 江协科技 (jiangxiekeji.com), 0.96寸OLED驱动程序 V2.0.")
    lines.append(" * Bitmaps are byte-for-byte identical to the original; only the ChineseCell_t")
    lines.append(" * Index strings were converted from GB2312 to UTF-8 (Index[5], 4 bytes + NUL max).")
    lines.append(f" * Source encoding detected: {source_encoding}.")
    lines.append(" * Generated by tools/convert_fonts.py -- do not edit by hand.")
    lines.append(" */")
    lines.append('#include "oled_font.h"')
    lines.append("")
    lines.append("/******** ASCII 8x16 (0x20..0x7E), 95 glyphs ********/")
    lines.append("const uint8_t oled_font_ascii_8x16[][16] = {")
    for idx in range(95):
        ch = chr(0x20 + idx)
        label = ch if ch not in ("\\", "*/") else "?"
        lines.append(f"    /* 0x{0x20 + idx:02X} '{label}' */")
        lines.append(format_row(ascii_8x16[idx * 16 : (idx + 1) * 16], "    "))
    lines.append("};")
    lines.append("")
    lines.append("/******** ASCII 6x8 (0x20..0x7E), 95 glyphs ********/")
    lines.append("const uint8_t oled_font_ascii_6x8[][6] = {")
    for idx in range(95):
        ch = chr(0x20 + idx)
        label = ch if ch not in ("\\", "*/") else "?"
        lines.append(f"    /* 0x{0x20 + idx:02X} '{label}' */")
        lines.append(format_row(ascii_6x8[idx * 6 : (idx + 1) * 6], "    "))
    lines.append("};")
    lines.append("")
    lines.append("/******** Chinese 16x16, UTF-8 index, fallback cell last ********/")
    lines.append("const oled_font_cell_t oled_font_cn_16x16[] = {")
    for cell in cells:
        ch = cell["index"]
        utf8_hex = hex_bytes(cell["utf8"]) if cell["utf8"] else "(empty)"
        if ch:
            gb_hex = hex_bytes(ch.encode("gb2312"))
            lines.append(f'    {{ "{ch}", /* GB2312 {gb_hex} -> UTF-8 {utf8_hex} */ {{')
        else:
            lines.append('    { "", /* fallback glyph */ {')
        lines.append(format_bytes(cell["data"], 16, "        "))
        lines.append("    } },")
    lines.append("};")
    lines.append("")
    lines.append("/******** 16x16 test image (Diode) ********/")
    lines.append("const uint8_t oled_image_diode[32] = {")
    lines.append(format_bytes(diode, 16, "    "))
    lines.append("};")

    content = "\n".join(lines) + "\n"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(content, encoding="utf-8", newline="\n")

    digest = hashlib.sha256(content.encode("utf-8")).hexdigest()
    print(f"source : {src} ({source_encoding})")
    print(f"output : {out} ({len(content.encode('utf-8'))} bytes, sha256={digest})")
    print(f"glyphs : ASCII 8x16={len(ascii_8x16)//16}, ASCII 6x8={len(ascii_6x8)//6}, "
          f"Chinese={len(real_cells)} + fallback, Diode={len(diode)} bytes")
    for cell in cells:
        ch = cell["index"]
        if not ch:
            print("  cell: <fallback>")
            continue
        print(f"  cell: {ch!r} GB2312={hex_bytes(ch.encode('gb2312'))} "
              f"UTF-8={hex_bytes(cell['utf8'])} ({len(cell['utf8'])} bytes)")
    print(f"sample {sample!r}: all non-ASCII glyphs found (世界。) and ASCII is in the 95-glyph table")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--src",
        type=pathlib.Path,
        required=True,
        help="path to the upstream GB2312 OLED_Data.c (not included in this repository)",
    )
    parser.add_argument("--out", type=pathlib.Path, default=DEFAULT_OUT)
    args = parser.parse_args()
    try:
        generate(args.src, args.out)
    except Exception as exc:  # noqa: BLE001 - report and fail the build step
        print(f"error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
