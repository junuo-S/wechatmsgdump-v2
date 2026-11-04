# -*- coding: utf-8 -*-
"""当前登录用户信息（wxid / 昵称 / 微信号 / 备注），来自已解密的 contact.db。"""
import os
import re
import sqlite3

PHONE_RE = re.compile(rb"1[3-9]\d{9}")


def _open(path):
    return sqlite3.connect("file:%s?mode=ro" % path.replace("\\", "/"), uri=True)


def _q(name):
    return '"' + name.replace('"', '""') + '"'


def _find(dec_dir, sub, filename):
    cand = os.path.join(dec_dir, sub, filename)
    if os.path.exists(cand):
        return cand
    for root, _dirs, files in os.walk(dec_dir):
        if filename in files:
            return os.path.join(root, filename)
    return None


def _cell(value):
    """blob 只保留长度/前缀/可打印手机号，避免把整块二进制带出来。"""
    if isinstance(value, (bytes, bytearray)):
        return {"len": len(value), "hex": bytes(value)[:64].hex(),
                "phones": [m.group().decode() for m in PHONE_RE.finditer(bytes(value))]}
    return value


def read_user(dec_dir, wxid=None):
    out = {"wxid": wxid}
    path = _find(dec_dir, "contact", "contact.db")
    if not path:
        return dict(out, error="找不到已解密的 contact.db")
    con = _open(path)
    try:
        tables = [r[0] for r in con.execute(
            "select name from sqlite_master where type='table'")]
        table, cols = None, []
        for t in tables:
            names = [r[1] for r in con.execute("pragma table_info(%s)" % _q(t))]
            if "username" in names and ("nick_name" in names or "alias" in names):
                table, cols = t, names
                break
        if table is None:
            return dict(out, error="contact.db 中找不到联系人表", tables=tables)
        out.update(contact_table=table, contact_count=con.execute(
            "select count(*) from %s" % _q(table)).fetchone()[0])
        row = con.execute("select * from %s where username = ?" % _q(table),
                          (wxid,)).fetchone() if wxid else None
        if row:
            rec = {name: _cell(v) for name, v in zip(cols, row)}
            out["self"] = rec
            out["nick_name"] = rec.get("nick_name")
            out["alias"] = rec.get("alias")
            out["remark"] = rec.get("remark")
    finally:
        con.close()

    sess = _find(dec_dir, "session", "session.db")
    if sess:
        try:
            con = _open(sess)
            try:
                for t in [r[0] for r in con.execute(
                        "select name from sqlite_master where type='table'")]:
                    if "session" in t.lower():
                        out["session_count"] = con.execute(
                            "select count(*) from %s" % _q(t)).fetchone()[0]
                        break
            finally:
                con.close()
        except Exception:
            pass
    return out
