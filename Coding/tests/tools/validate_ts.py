#!/usr/bin/env python3
"""Validate a Qt .ts translation file.

Checks enforced by this repository:
    * every <source> is English (no CJK characters);
    * every message has a non-empty translation (or a full set of plural forms);
    * %1/%2... placeholders are preserved between source and translation;
    * unfinished / obsolete messages are reported.

Exit code 0 means the file is usable; 1 means at least one check failed.
"""

import argparse
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

CJK = re.compile(r"[\u3400-\u4dbf\u4e00-\u9fff\uf900-\ufaff\U00020000-\U0002ffff]")
PLACEHOLDER = re.compile(r"%[nL]?[0-9]+|%n")


def placeholders(text):
    return sorted(PLACEHOLDER.findall(text or ""))


def fail(problems, message):
    problems.append(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ts", nargs="?", type=Path, help="path to a .ts file")
    parser.add_argument("--strict", action="store_true", help="treat warnings as errors")
    parser.add_argument("--allow-chinese-source", action="store_true",
                        help="do not require English <source> strings")
    args = parser.parse_args()

    default_ts = Path(__file__).resolve().parents[2] / "msgui" / "i18n" / "msgui_zh_CN.ts"
    ts_path = args.ts or default_ts
    if not ts_path.is_file():
        print("FAIL: no such file: {}".format(ts_path), file=sys.stderr)
        return 1

    try:
        root = ET.parse(str(ts_path)).getroot()
    except ET.ParseError as error:
        print("FAIL: invalid XML: {}".format(error), file=sys.stderr)
        return 1

    if root.tag != "TS":
        print("FAIL: root element is <{}>, expected <TS>".format(root.tag), file=sys.stderr)
        return 1

    problems = []
    warnings = []
    message_count = 0
    contexts = []
    for context in root.findall("context"):
        name_node = context.find("name")
        context_name = name_node.text if name_node is not None and name_node.text else "<unnamed>"
        contexts.append(context_name)
        for message in context.findall("message"):
            message_count += 1
            source_node = message.find("source")
            source = source_node.text if source_node is not None else None
            location = "{}: {}".format(context_name, source or "<empty source>")

            if message.get("obsolete") == "yes":
                warnings.append("obsolete message: " + location)
                continue

            if not source or not source.strip():
                fail(problems, "empty source: " + location)
                continue

            if not args.allow_chinese_source and CJK.search(source):
                fail(problems, "non-English source: " + location)

            translation = message.find("translation")
            if translation is None:
                fail(problems, "missing <translation>: " + location)
                continue
            if translation.get("type") == "unfinished":
                warnings.append("unfinished translation: " + location)

            forms = translation.findall("numerusform")
            if message.get("numerus") == "yes":
                if not forms:
                    fail(problems, "missing <numerusform>: " + location)
                for form in forms:
                    if not (form.text or "").strip():
                        fail(problems, "empty <numerusform>: " + location)
                texts = [form.text or "" for form in forms]
            else:
                text = translation.text or ""
                if not text.strip():
                    fail(problems, "empty translation: " + location)
                texts = [text]

            expected = placeholders(source)
            for text in texts:
                if placeholders(text) != expected:
                    fail(problems, "placeholder mismatch ({%s} vs {%s}): {}".format(
                        " ".join(expected), " ".join(placeholders(text)), location))

    if root.findall("context") and not contexts:
        warnings.append("no translation contexts found")

    print("{}: contexts={} messages={}".format(ts_path, len(contexts), message_count))
    for warning in warnings:
        print("warning: " + warning)
    for problem in problems:
        print("error: " + problem, file=sys.stderr)

    if problems or (args.strict and warnings):
        print("FAIL: {} error(s), {} warning(s)".format(len(problems), len(warnings)), file=sys.stderr)
        return 1
    print("OK: {} error(s), {} warning(s)".format(len(problems), len(warnings)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
