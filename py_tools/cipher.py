# -*- coding: utf-8 -*-
"""SQLCipher 4 页解密（微信 4.x），含 WAL 帧合并与 sqlite3 自检。

    file = [16B salt][N × 4096B 页]
    page1: ct=file[16:4016] IV=file[4016:4032]
    其它 : ct=file[0:4016]  IV=file[4016:4032]
    明文页: page1 ? "SQLite format 3\\0" + pt + 0x00*80 : pt + 0x00*80
"""
import json
import os
import struct

import locate

PAGE, RESERVE = 4096, 80
IV_OFF = PAGE - RESERVE
SQLITE_HDR = b"SQLite format 3\x00"
KNOWN_PT = bytes.fromhex("1000020250402020")      # page1 明文前 8 字节
WAL_MAGIC = (0x377F0682, 0x377F0683)
_PAGE_TYPES = (2, 5, 10, 13)


class DecryptError(Exception):
    pass


def _cbc(key):
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

    def dec(iv, data):
        d = Cipher(algorithms.AES(key), modes.CBC(iv)).decryptor()
        return d.update(data) + d.finalize()

    return dec


def read_head(path, size=PAGE):
    try:
        with open(path, "rb") as f:
            buf = f.read(size)
    except OSError:
        return None
    return buf if len(buf) == size else None


def page1_ok(key, head):
    """唯一可信的判 key 方法（误报 2^-64）。"""
    try:
        pt = _cbc(key)(head[IV_OFF:IV_OFF + 16], head[16:32])
    except Exception:
        return False
    return pt[:8] == KNOWN_PT


def decrypt_database(src, dst, key, with_wal=True):
    head = read_head(src)
    if head is None:
        raise DecryptError("读不到 %s" % src)
    if not page1_ok(key, head):
        raise DecryptError("密钥不匹配: %s" % src)

    with open(src, "rb") as f:
        raw = f.read()
    dec = _cbc(key)
    out = bytearray()
    for i in range(len(raw) // PAGE):
        pg = raw[i * PAGE:(i + 1) * PAGE]
        iv = pg[IV_OFF:IV_OFF + 16]
        if i == 0:
            out += SQLITE_HDR + dec(iv, pg[16:IV_OFF]) + b"\x00" * RESERVE
        else:
            out += dec(iv, pg[0:IV_OFF]) + b"\x00" * RESERVE

    stat = {"pages": len(raw) // PAGE, "wal_pages": 0, "wal_frames": 0, "wal_error": None}
    if with_wal and os.path.exists(src + "-wal"):
        try:
            pages, frames = _wal_pages(src + "-wal", key)
        except Exception as e:              # WAL 只是"更新的页"，坏了不影响主库
            pages, frames = {}, 0
            stat["wal_error"] = str(e)
        for pgno, page in sorted(pages.items()):
            off = (pgno - 1) * PAGE
            if off >= len(out):
                out += b"\x00" * (off - len(out))
            out[off:off + PAGE] = page
            stat["wal_pages"] += 1
        stat["wal_frames"] = frames

    os.makedirs(os.path.dirname(os.path.abspath(dst)) or ".", exist_ok=True)
    with open(dst, "wb") as f:
        f.write(out)
    return stat


def _wal_pages(path, key):
    """返回 ({pgno: 明文页}, 总帧数)。同页取最后一帧。"""
    with open(path, "rb") as f:
        raw = f.read()
    if len(raw) < 32:
        return {}, 0
    magic, _ver, page_size = struct.unpack(">III", raw[:12])
    if magic not in WAL_MAGIC or page_size != PAGE:
        raise DecryptError("WAL 头异常: magic=0x%08X page=%d" % (magic, page_size))

    dec = _cbc(key)
    pages, frames, off = {}, 0, 32
    while off + 24 + PAGE <= len(raw):
        pgno = struct.unpack(">I", raw[off:off + 4])[0]
        ct = raw[off + 24:off + 24 + PAGE]
        off += 24 + PAGE
        if pgno == 0:
            break
        frames += 1
        iv = ct[IV_OFF:IV_OFF + 16]
        for cand in (dec(iv, ct[:IV_OFF]) + b"\x00" * RESERVE,
                     ct[:16] + dec(iv, ct[16:IV_OFF]) + b"\x00" * RESERVE):
            if cand[:16] == SQLITE_HDR or cand[0] in _PAGE_TYPES:
                pages[pgno] = cand
                break
    return pages, frames


def verify(path):
    import sqlite3
    try:
        con = sqlite3.connect("file:%s?mode=ro" % path.replace("\\", "/"), uri=True)
        try:
            n = con.execute(
                "select count(*) from sqlite_master where type='table'").fetchone()[0]
            return {"ok": True, "tables": n, "error": None}
        finally:
            con.close()
    except Exception as e:
        return {"ok": False, "tables": 0, "error": str(e)}


def decrypt_all(data_dir, keys, out_dir, with_wal=True, verbose=True):
    root = os.path.join(data_dir, locate.DB_SUBDIR)
    dbs = locate.collect_dbs(data_dir)
    res = {"ok": {}, "skipped": {}, "failed": {}}
    if verbose:
        print("解密 %d 个库 -> %s" % (len(dbs), os.path.abspath(out_dir)))
    for src in dbs:
        rel = os.path.relpath(src, root)
        if rel not in keys:
            res["skipped"][rel] = "无密钥"
            continue
        dst = os.path.join(out_dir, rel)
        try:
            st = decrypt_database(src, dst, bytes.fromhex(keys[rel]), with_wal)
        except Exception as e:
            res["failed"][rel] = str(e)
            if verbose:
                print("  BAD  %-34s %s" % (rel, e))
            continue
        v = verify(dst)
        if v["ok"]:
            st.update(v)
            res["ok"][rel] = st
            if verbose:
                print("  OK   %-34s %3d 表 %5d 页%s"
                      % (rel, v["tables"], st["pages"],
                         (" +%d WAL 页" % st["wal_pages"]) if st["wal_pages"] else ""))
        else:
            res["failed"][rel] = v["error"]
            if verbose:
                print("  BAD  %-34s %s" % (rel, v["error"]))

    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, "keys.json"), "w", encoding="utf-8") as f:
        json.dump({"wxid": locate.account_wxid(data_dir), "keys": keys},
                  f, ensure_ascii=False, indent=1, sort_keys=True)
    with open(os.path.join(out_dir, "manifest.json"), "w", encoding="utf-8") as f:
        json.dump(res, f, ensure_ascii=False, indent=1)
    if verbose:
        print("完成：成功 %d，无密钥 %d，失败 %d"
              % (len(res["ok"]), len(res["skipped"]), len(res["failed"])))
    return res


def valid_key_count(data_dir, keys):
    """缓存里仍有效的 key 数（页面级校验，不碰微信）。"""
    root = os.path.join(data_dir, locate.DB_SUBDIR)
    n = 0
    for rel, hexkey in keys.items():
        head = read_head(os.path.join(root, rel))
        if head and page1_ok(bytes.fromhex(hexkey), head):
            n += 1
    return n
