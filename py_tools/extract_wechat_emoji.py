# -*- coding: utf-8 -*-
"""Extract the built-in emoji resources from a pinned WeChat 4.2.1.11 build.

The extractor reads the Qt resource arrays which the Windows client links into
Weixin.dll.  It deliberately pins both the executable hash and the three array
offsets: this is provenance for one observable build, not a promise that a
future WeChat release keeps the same layout.

Usage:
    python py_tools/extract_wechat_emoji.py
    python py_tools/extract_wechat_emoji.py --source D:/path/to/Weixin.dll
    python py_tools/extract_wechat_emoji.py --check

The output contains the original PNG bytes, a small runtime manifest and a
SHA-256 record.  Running the extractor does not start WeChat or touch user
data.  Only deliberately verified bracket aliases are emitted for rendering.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import sys
import zlib
from pathlib import Path
from typing import Dict, Iterable, List, Tuple
from xml.etree import ElementTree


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_OUTPUT = ROOT / "Coding" / "msgcore" / "resource" / "emoji"
WECHAT_VERSION = "4.2.1.11"
WECHAT_SHA256 = "e1d01a986b4f23288847b684e9fceb3e1bda873231ae856bb365db5d0bd02bd5"
DEFAULT_SOURCE = Path(r"C:\software\Tencent\Weixin\4.2.1.11\Weixin.dll")

# Linked Qt resource arrays (qt_resource_name / qt_resource_struct /
# qt_resource_data) in the pinned PE image.
NAMES_OFFSET = 0x87A9BA0
TREE_OFFSET = 0x87AB0F0
PAYLOADS_OFFSET = 0x869D4D0
TREE_NODE_COUNT = 154
TREE_NODE_SIZE = 22
RESOURCE_VERSION = 3

# The legacy table is one NUL-terminated UTF-8 string.  Its five lanes are
# Chinese slash codes (99), emoticon codes (105), and CN/TW/EN bracket forms
# (105 each).  Only the bracket lanes have a proven index-to-image mapping.
LEGACY_TABLE_OFFSET = 0x9929460
LEGACY_CN_START = 204
CLASSIC_COUNT = 105

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
XML_PREFIX = b'<?xml version="1.0" encoding="utf-8"?>'


class ExtractionError(RuntimeError):
    pass


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def u16(data: bytes, offset: int) -> int:
    return struct.unpack_from(">H", data, offset)[0]


def u32(data: bytes, offset: int) -> int:
    return struct.unpack_from(">I", data, offset)[0]


def decode_zlib_resource(payload: bytes) -> bytes:
    if len(payload) < 6:
        raise ExtractionError("compressed Qt resource is truncated")
    expected = int.from_bytes(payload[:4], "big")
    try:
        result = zlib.decompress(payload[4:])
    except zlib.error as error:
        raise ExtractionError(f"bad Qt compressed resource: {error}") from error
    if len(result) != expected:
        raise ExtractionError(
            f"Qt resource inflated to {len(result)} bytes, expected {expected}"
        )
    return result


class EmbeddedQtResources:
    """Reader for the three length-prefixed static Qt resource arrays."""

    def __init__(self, binary: bytes):
        self.binary = binary
        self.names: Dict[int, str] = {}
        self.files: Dict[str, bytes] = {}
        self.flags: Dict[str, int] = {}
        self._parse()

    def _parse(self) -> None:
        position = NAMES_OFFSET
        while position < TREE_OFFSET - 6:
            length = u16(self.binary, position)
            end = position + 6 + length * 2
            if not 1 <= length <= 300 or end > TREE_OFFSET - 6:
                raise ExtractionError(
                    f"invalid Qt resource name at file offset {position:#x}"
                )
            try:
                name = self.binary[position + 6 : end].decode("utf-16-be")
            except UnicodeDecodeError as error:
                raise ExtractionError(
                    f"invalid Qt resource name at file offset {position:#x}"
                ) from error
            self.names[position - NAMES_OFFSET] = name
            position = end

        for index in range(TREE_NODE_COUNT):
            node = TREE_OFFSET + index * TREE_NODE_SIZE
            name_offset, flags = struct.unpack_from(">IH", self.binary, node)
            if name_offset not in self.names:
                raise ExtractionError(f"tree node {index} has an unknown name")
            if flags & 0x02:  # Qt directory flag
                continue
            data_offset = u32(self.binary, node + 10)
            stored_length = u32(self.binary, PAYLOADS_OFFSET + data_offset)
            start = PAYLOADS_OFFSET + data_offset + 4
            payload = self.binary[start : start + stored_length]
            if len(payload) != stored_length:
                raise ExtractionError("truncated Qt resource payload")
            if flags & 0x01:
                payload = decode_zlib_resource(payload)
            elif flags & 0x04:
                raise ExtractionError("zstd-compressed Qt resource is not supported")
            name = self.names[name_offset]
            if name in self.files:
                raise ExtractionError(f"duplicate Qt resource name: {name}")
            self.files[name] = payload
            self.flags[name] = flags


def split_legacy_table(text: str) -> List[str]:
    """Split on unescaped '|' and unescape the resource's single escapes."""

    parts: List[str] = []
    start = 0
    for index, character in enumerate(text):
        if character != "|":
            continue
        backslashes = 0
        previous = index - 1
        while previous >= 0 and text[previous] == "\\":
            backslashes += 1
            previous -= 1
        if backslashes % 2 == 0:
            parts.append(re.sub(r"\\(.)", r"\1", text[start:index]))
            start = index + 1
    parts.append(re.sub(r"\\(.)", r"\1", text[start:]))
    return parts


def require_bracket_alias(value: str, context: str) -> str:
    if len(value) < 3 or not value.startswith("[") or not value.endswith("]"):
        raise ExtractionError(f"{context}: expected a complete bracket alias, got {value!r}")
    return value


def unique_append(values: List[str], value: str) -> None:
    if value not in values:
        values.append(value)


def build_catalog(binary: bytes) -> Tuple[Dict, Dict[str, bytes]]:
    resources = EmbeddedQtResources(binary)
    images = {
        name: data
        for name, data in resources.files.items()
        if name.lower().endswith(".png")
    }
    if len(images) != 150:
        raise ExtractionError(f"expected 150 emoji PNGs, found {len(images)}")
    for name, data in images.items():
        if not data.startswith(PNG_SIGNATURE):
            raise ExtractionError(f"{name} does not carry a PNG signature")

    table_end = binary.index(b"\0", LEGACY_TABLE_OFFSET)
    legacy = split_legacy_table(
        binary[LEGACY_TABLE_OFFSET:table_end].decode("utf-8")
    )
    if len(legacy) != 519:
        raise ExtractionError(f"expected 519 legacy aliases, found {len(legacy)}")

    emojis: List[Dict] = []
    output: Dict[str, bytes] = {}
    used_images = set()

    # Classical expression_i.png corresponds positionally to the CN/TW/EN
    # bracket lanes.  Older slash/emoticon lanes are intentionally not guessed.
    for index in range(CLASSIC_COUNT):
        number = index + 1
        source_name = f"expression_{number}.png"
        if source_name not in images:
            raise ExtractionError(f"missing classical image {source_name}")
        lang_values = {
            "zh_cn": [legacy[LEGACY_CN_START + index]],
            "zh_tw": [legacy[LEGACY_CN_START + CLASSIC_COUNT + index]],
            "en": [legacy[LEGACY_CN_START + 2 * CLASSIC_COUNT + index]],
        }
        aliases: Dict[str, List[str]] = {}
        for language, tokens in lang_values.items():
            aliases[language] = []
            for token in tokens:
                unique_append(
                    aliases[language],
                    require_bracket_alias(token, f"classic {number}/{language}"),
                )
        image_name = f"wechat/classic/{number:03d}.png"
        output[image_name] = images[source_name]
        used_images.add(source_name)
        emojis.append(
            {
                "id": f"wechat.classic.{number:03d}",
                "kind": "classic",
                "priority": 100,
                "image": image_name,
                "sourceName": source_name,
                "aliases": aliases,
            }
        )

    modern_root = ElementTree.fromstring(resources.files["newemoji-config.xml"])
    if modern_root.tag != "newemoji" or len(list(modern_root)) != 45:
        raise ExtractionError("unexpected newemoji-config.xml structure")
    modern_ids = set()
    for entry in modern_root:
        if entry.tag != "emoji":
            raise ExtractionError(f"unexpected modern record {entry.tag}")
        fields = {child.tag: (child.text or "").strip() for child in entry}
        for required in (
            "key",
            "cn-value",
            "qq-value",
            "en-value",
            "tw-value",
            "th-value",
            "fileName",
            "eggIndex",
        ):
            if required not in fields:
                raise ExtractionError(f"modern record is missing {required}")
        source_name = fields["fileName"]
        if source_name not in images:
            raise ExtractionError(f"modern record refers to missing {source_name}")
        egg_index = int(fields["eggIndex"])
        emoji_id = f"wechat.modern.{egg_index}"
        if emoji_id in modern_ids:
            raise ExtractionError(f"duplicate modern eggIndex {egg_index}")
        modern_ids.add(emoji_id)
        aliases = {}
        language_fields = {
            "zh_cn": "cn-value",
            "qq": "qq-value",
            "zh_tw": "tw-value",
            "en": "en-value",
            "th": "th-value",
        }
        for language, field in language_fields.items():
            aliases[language] = [
                require_bracket_alias(
                    fields[field], f"modern {egg_index}/{language}"
                )
            ]
        # Keep the panel key as provenance even when it repeats a value field.
        aliases["key"] = [
            require_bracket_alias(fields["key"], f"modern {egg_index}/key")
        ]
        image_name = f"wechat/modern/{egg_index}.png"
        output[image_name] = images[source_name]
        used_images.add(source_name)
        emojis.append(
            {
                "id": emoji_id,
                "kind": "modern",
                "priority": 200,
                "image": image_name,
                "sourceName": source_name,
                "eggIndex": egg_index,
                "aliases": aliases,
            }
        )

    if used_images != set(images):
        unused = sorted(set(images) - used_images)
        raise ExtractionError(f"unmapped embedded images: {unused}")

    # Check the catalog-wide resolution rules instead of silently choosing a
    # picture when two records claim the same display token.
    resolved: Dict[str, Tuple[int, str]] = {}
    collisions: List[Dict] = []
    for emoji in emojis:
        all_aliases = {
            token for tokens in emoji["aliases"].values() for token in tokens
        }
        for token in sorted(all_aliases):
            key = token.casefold()
            previous = resolved.get(key)
            if previous is not None and previous[1] != emoji["id"]:
                previous_priority = previous[0]
                collisions.append(
                    {
                        "alias": token,
                        "earlier": previous[1],
                        "later": emoji["id"],
                        "winner": emoji["id"]
                        if emoji["priority"] > previous_priority
                        else previous[1],
                    }
                )
                if emoji["priority"] == previous_priority:
                    raise ExtractionError(
                        f"unresolved alias conflict {token!r}: "
                        f"{previous[1]} vs {emoji['id']}"
                    )
            if previous is None or emoji["priority"] >= previous[0]:
                resolved[key] = (emoji["priority"], emoji["id"])

    manifest = {
        "schemaVersion": 1,
        "lookup": "ascii-case-insensitive",
        "source": {
            "application": "WeChat",
            "version": WECHAT_VERSION,
            "platform": "Windows",
            "binary": "Weixin.dll",
            "sha256": WECHAT_SHA256,
            "resourceVersion": RESOURCE_VERSION,
            "resourceNodeCount": TREE_NODE_COUNT,
            "emojis": len(emojis),
        },
        "emojis": emojis,
        "crossGroupCollisions": collisions,
    }
    manifest_bytes = (
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n"
    ).encode("utf-8")
    output["wechat.json"] = manifest_bytes

    checksum_lines = []
    for relative in sorted(output):
        if relative == "checksums.sha256":
            continue
        checksum_lines.append(f"{sha256(output[relative])}  {relative}")
    output["checksums.sha256"] = ("\n".join(checksum_lines) + "\n").encode("utf-8")
    return manifest, output


def read_source(path: Path) -> bytes:
    try:
        data = path.read_bytes()
    except OSError as error:
        raise ExtractionError(f"cannot read {path}: {error}") from error
    actual = sha256(data)
    if actual != WECHAT_SHA256:
        raise ExtractionError(
            "refusing an unpinned Weixin.dll because resource offsets are "
            f"version-specific (expected {WECHAT_SHA256}, got {actual})"
        )
    return data


def write_outputs(destination: Path, output: Dict[str, bytes]) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    for relative, data in output.items():
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)


def check_outputs(destination: Path, output: Dict[str, bytes]) -> bool:
    mismatches = []
    for relative, data in output.items():
        target = destination / relative
        if not target.is_file():
            mismatches.append(f"missing {relative}")
        elif target.read_bytes() != data:
            mismatches.append(f"changed {relative}")
    return not mismatches, mismatches


def main(argv: Iterable[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT)
    parser.add_argument(
        "--check",
        action="store_true",
        help="re-extract and compare with existing generated files without writing",
    )
    args = parser.parse_args(list(argv) if argv is not None else None)
    try:
        binary = read_source(args.source)
        manifest, output = build_catalog(binary)
    except (ExtractionError, OSError, ValueError, zlib.error) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2
    if args.check:
        ok, mismatches = check_outputs(args.output, output)
        if not ok:
            for line in mismatches:
                print(line, file=sys.stderr)
            return 1
        print("emoji resources match the pinned source")
        return 0
    write_outputs(args.output, output)
    aliases = sum(
        len(set(token for tokens in emoji["aliases"].values() for token in tokens))
        for emoji in manifest["emojis"]
    )
    print(
        f"wrote {manifest['source']['emojis']} emoji ({aliases} distinct aliases), "
        f"{len(output) - 1} generated files to {args.output}"
    )
    print(f"provenance conflicts resolved across groups: {len(manifest['crossGroupCollisions'])}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
