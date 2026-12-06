#!/usr/bin/env python3
"""Read-only inspection helpers for a decrypted WeChat merged database.

The viewer test suite can open a real database when ``WECHATMSGDUMP_VIEW_DB``
points at one (see ``tests/msgcore/view/view_real_integration_test.cpp``).
These helpers are the manual counterpart: they never write to the database and
never print display names, remarks or avatars, only account ids and raw bodies.

Examples:
    python inspect_db.py tables       --db merged_db.db
    python inspect_db.py conversations --db merged_db.db --limit 12
    python inspect_db.py row          --db merged_db.db --table Msg_xxx --local-id 113
    python inspect_db.py prefixes     --db merged_db.db --table Msg_xxx
    python inspect_db.py body         --db merged_db.db --table Msg_xxx --local-id 113 --zstd-dll zstd.dll

Compressed (zstd) payloads are decoded only when ``--zstd-dll`` is given; the
build output ships one at ``build/output/bin/zstd.dll``.
"""

import argparse
import ctypes
import sqlite3
import sys
from collections import Counter, defaultdict


def connect_readonly(path):
    uri = "file:" + path.replace("\\", "/") + "?mode=ro&immutable=1"
    connection = sqlite3.connect(uri, uri=True)
    connection.text_factory = lambda raw: raw.decode("utf-8", "replace")
    return connection


class ZstdDecoder:
    """Minimal ctypes wrapper around ZSTD_decompress from the shipped zstd.dll."""

    def __init__(self, dll_path):
        self.library = ctypes.CDLL(dll_path)
        self.library.ZSTD_getFrameContentSize.restype = ctypes.c_ulonglong
        self.library.ZSTD_getFrameContentSize.argtypes = [ctypes.c_char_p, ctypes.c_size_t]
        self.library.ZSTD_decompress.restype = ctypes.c_size_t
        self.library.ZSTD_decompress.argtypes = [ctypes.c_void_p, ctypes.c_size_t,
                                                 ctypes.c_char_p, ctypes.c_size_t]
        self.library.ZSTD_isError.restype = ctypes.c_uint
        self.library.ZSTD_isError.argtypes = [ctypes.c_size_t]

    def decompress(self, data):
        size = self.library.ZSTD_getFrameContentSize(data, len(data))
        if size in (0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFE):
            capacity = max(len(data) * 8, 1 << 20)
        else:
            capacity = int(size)
        for _ in range(6):
            buffer = ctypes.create_string_buffer(capacity)
            written = self.library.ZSTD_decompress(buffer, capacity, data, len(data))
            if not self.library.ZSTD_isError(written):
                return buffer.raw[:written]
            capacity *= 4
        return None


def decode_payload(value, decoder):
    """Return a readable string for a TEXT or zstd BLOB payload, else None."""
    if value is None:
        return None
    if isinstance(value, str):
        return value
    raw = bytes(value)
    if decoder is None:
        return None
    decoded = decoder.decompress(raw)
    return decoded.decode("utf-8", "replace") if decoded is not None else None


def column_names(connection, table):
    return [row[1] for row in connection.execute("pragma table_info({})".format(quote(table)))]


def quote(identifier):
    return '"' + identifier.replace('"', '""') + '"'


def message_columns(connection, table):
    names = column_names(connection, table)
    wanted = ["local_id", "server_id", "local_type", "create_time", "real_sender_id",
              "message_content", "compress_content", "status"]
    return [name for name in wanted if name in names], names


def command_tables(args):
    connection = connect_readonly(args.db)
    names = [row[0] for row in connection.execute(
        "select name from sqlite_master where type='table' order by name")]
    message_tables = [name for name in names if name.startswith("Msg_")]
    print("tables={} message_tables={}".format(len(names), len(message_tables)))
    for key in ("SessionTable", "contact", "name2id", "MSG"):
        print("{}={}".format(key, key in names))
    for table in message_tables[:8]:
        try:
            count = connection.execute("select count(*) from {}".format(quote(table))).fetchone()[0]
        except sqlite3.Error as error:
            print("  {}: error {}".format(table, error))
            continue
        print("  {} rows={}".format(table, count))
    return 0


def command_conversations(args):
    connection = connect_readonly(args.db)
    columns = column_names(connection, "SessionTable")
    order = "sort_timestamp" if "sort_timestamp" in columns else "rowid"
    where = " where is_hidden=0" if "is_hidden" in columns else ""
    rows = connection.execute(
        "select username from SessionTable{0} order by {1} desc".format(where, order)).fetchall()
    shown = 0
    for username in (row[0] for row in rows):
        # The viewer model drops the pseudo accounts used for official brand feeds.
        if not args.include_system and "sessionholder" in username:
            continue
        print("{} {}".format(shown, username))
        shown += 1
        if shown >= args.limit:
            break
    return 0


def command_row(args):
    connection = connect_readonly(args.db)
    decoder = ZstdDecoder(args.zstd_dll) if args.zstd_dll else None
    columns, available = message_columns(connection, args.table)
    if not columns:
        print("FAIL: no known message columns in {}: {}".format(args.table, available), file=sys.stderr)
        return 1
    selection = ", ".join(quote(name) for name in columns)
    row = connection.execute("select {} from {} where local_id=?".format(selection, quote(args.table)),
                             (args.local_id,)).fetchone()
    if row is None:
        print("FAIL: no message with local_id={}".format(args.local_id), file=sys.stderr)
        return 1
    values = dict(zip(columns, row))
    print("table={} local_id={}".format(args.table, values.get("local_id")))
    for key in ("server_id", "local_type", "create_time", "real_sender_id", "status"):
        if key in values:
            print("{}={}".format(key, values[key]))
    for key in ("message_content", "compress_content"):
        if key not in values:
            continue
        text = decode_payload(values[key], decoder)
        if text is not None:
            print("{}={!r}".format(key, text[: args.max_length]))
        elif values[key] is not None:
            print("{}=<{} bytes, compressed or undecodable>".format(key, len(values[key])))
        else:
            print("{}=<null>".format(key))
    return 0


def command_body(args):
    connection = connect_readonly(args.db)
    decoder = ZstdDecoder(args.zstd_dll) if args.zstd_dll else None
    columns, available = message_columns(connection, args.table)
    if "message_content" not in columns or "compress_content" not in available:
        print("FAIL: table {} has no message payload: {}".format(args.table, available), file=sys.stderr)
        return 1
    row = connection.execute(
        "select message_content, compress_content, local_type from {} where local_id=?".format(quote(args.table)),
        (args.local_id,)).fetchone()
    if row is None:
        print("FAIL: no message with local_id={}".format(args.local_id), file=sys.stderr)
        return 1
    text = decode_payload(row[0], decoder) or decode_payload(row[1], decoder)
    if text is None:
        print("FAIL: payload is compressed; pass --zstd-dll", file=sys.stderr)
        return 1
    print(text[: args.max_length])
    return 0


def command_prefixes(args):
    connection = connect_readonly(args.db)
    decoder = ZstdDecoder(args.zstd_dll) if args.zstd_dll else None
    columns, available = message_columns(connection, args.table)
    if "message_content" not in columns:
        print("FAIL: table {} has no message_content".format(args.table), file=sys.stderr)
        return 1
    selection = "message_content, real_sender_id" if "real_sender_id" in available else "message_content, null"
    query = "select {} from {} where (local_type & 2147483647) = 1 limit ?".format(selection, quote(args.table))
    prefixes = Counter()
    senders = defaultdict(Counter)
    total = 0
    for payload, sender in connection.execute(query, (args.limit,)):
        text = decode_payload(payload, decoder)
        total += 1
        if not text or ":\n" not in text:
            continue
        prefix, _, rest = text.partition(":\n")
        if 2 <= len(prefix) <= 64 and " " not in prefix and not rest.startswith(" "):
            prefixes[prefix] += 1
            senders[prefix][sender] += 1
    print("scanned={} rows_with_prefix={}".format(total, sum(prefixes.values())))
    for prefix, count in prefixes.most_common(args.top):
        sender_counts = dict(senders[prefix])
        print("  {!r} count={} senders={}".format(prefix, count, sender_counts))
    return 0


def command_senders(args):
    connection = connect_readonly(args.db)
    rows = connection.execute(
        "select real_sender_id, count(*) from {} group by real_sender_id order by 2 desc limit ?".format(
            quote(args.table)), (args.top,)).fetchall()
    names = {}
    try:
        for row_id, username in connection.execute("select id, username from contact where id in ({})".format(
                ",".join("?" for _ in rows)), [row[0] for row in rows]):
            names[row_id] = username
    except sqlite3.Error:
        pass
    for sender, count in rows:
        print("real_sender_id={} count={} username={}".format(sender, count, names.get(sender, "")))
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    subparsers = parser.add_subparsers(dest="command", required=True)

    def add_common(sub):
        sub.add_argument("--db", required=True, help="path to a decrypted merged database")
        sub.add_argument("--zstd-dll", default=None, help="path to zstd.dll for compressed payloads")

    tables = subparsers.add_parser("tables", help="list tables and message table row counts")
    add_common(tables)
    tables.set_defaults(handler=command_tables)

    conversations = subparsers.add_parser("conversations", help="conversation order as the viewer shows it")
    add_common(conversations)
    conversations.add_argument("--limit", type=int, default=20)
    conversations.add_argument("--include-system", action="store_true",
                               help="also list the *sessionholder pseudo accounts")
    conversations.set_defaults(handler=command_conversations)

    row = subparsers.add_parser("row", help="print one message row by local_id")
    add_common(row)
    row.add_argument("--table", required=True)
    row.add_argument("--local-id", type=int, required=True)
    row.add_argument("--max-length", type=int, default=400)
    row.set_defaults(handler=command_row)

    body = subparsers.add_parser("body", help="print the decoded body of one message")
    add_common(body)
    body.add_argument("--table", required=True)
    body.add_argument("--local-id", type=int, required=True)
    body.add_argument("--max-length", type=int, default=4000)
    body.set_defaults(handler=command_body)

    prefixes = subparsers.add_parser("prefixes", help="count 'account:\\n' prefixes in text messages")
    add_common(prefixes)
    prefixes.add_argument("--table", required=True)
    prefixes.add_argument("--limit", type=int, default=20000)
    prefixes.add_argument("--top", type=int, default=15)
    prefixes.set_defaults(handler=command_prefixes)

    senders = subparsers.add_parser("senders", help="most frequent real_sender_id values")
    add_common(senders)
    senders.add_argument("--table", required=True)
    senders.add_argument("--top", type=int, default=15)
    senders.set_defaults(handler=command_senders)

    args = parser.parse_args()
    return args.handler(args)


if __name__ == "__main__":
    sys.exit(main())
