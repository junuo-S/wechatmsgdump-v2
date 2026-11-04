# -*- coding: utf-8 -*-
"""微信 4.x 数据库解密 CLI。

    cd py_tools
    python wx42.py info                     # 环境/账号/库数/密钥状态
    python wx42.py key --seconds 240        # 重启→登录窗口短时抓 key→抓齐摘 hook
    python wx42.py key --attach             # 不重启，只附着当前进程抓一次
    python wx42.py decrypt                  # 解密全部库（含 -wal）→ decrypted/
    python wx42.py profile                  # 读当前登录用户信息
"""
import argparse
import json
import os
import sys

import capture
import cipher
import locate
import userinfo

VERSION = "2.0.0"


def _data_dir(a):
    m = locate.main_process()
    return locate.resolve_data_dir(a.data_dir, m["pid"] if m else None)


def _keys_path(a, data_dir):
    return a.keys or os.path.join("keys", "%s.json" % locate.account_wxid(data_dir))


def cmd_info(a):
    data_dir = _data_dir(a)
    print("工具 %s  微信 %s" % (VERSION, locate.version() or "?"))
    m = locate.main_process()
    if m:
        print("进程 pid=%d（共 %d 个），持有 .db 句柄 %d" % (m["pid"], len(m["all"]), m["db_handles"]))
    else:
        print("进程 未运行")
    if not data_dir:
        print("数据目录 未找到（用 --data-dir 指定 <xwechat_files>/<wxid>_xxxx）")
        return 2
    dbs = locate.collect_dbs(data_dir)
    keys = capture.KeyStore(_keys_path(a, data_dir)).keys
    print("数据目录 %s" % data_dir)
    print("账号 %s，库 %d 个，密钥缓存 %d 条（有效 %d）"
          % (locate.account_wxid(data_dir), len(dbs), len(keys),
             cipher.valid_key_count(data_dir, keys)))
    return 0


def cmd_key(a):
    data_dir = _data_dir(a)
    if not data_dir:
        return 2
    capture.harvest(data_dir, _keys_path(a, data_dir), restart=not a.attach,
                    seconds=a.seconds, idle_stop=a.idle_stop)
    return 0


def cmd_decrypt(a):
    data_dir = _data_dir(a)
    if not data_dir:
        return 2
    keys = capture.KeyStore(_keys_path(a, data_dir)).keys
    if not keys:
        print("没有密钥缓存，先运行：python wx42.py key --seconds 240")
        return 2
    return 0 if cipher.decrypt_all(data_dir, keys, a.out, with_wal=not a.no_wal)["ok"] else 2


def cmd_profile(a):
    data_dir = _data_dir(a)
    wxid = locate.account_wxid(data_dir) if data_dir else a.wxid
    info = userinfo.read_user(a.dec_dir, wxid)
    if a.json:
        print(json.dumps(info, ensure_ascii=False, indent=1, default=str))
        return 0
    print("wxid    %s" % info.get("wxid"))
    print("昵称    %s" % (info.get("nick_name") or "-"))
    print("微信号  %s" % (info.get("alias") or "-"))
    print("备注    %s" % (info.get("remark") or "-"))
    print("联系人  %s    会话 %s" % (info.get("contact_count", "-"),
                                     info.get("session_count", "-")))
    if info.get("error"):
        print("错误:", info["error"])
    return 0


def main(argv=None):
    p = argparse.ArgumentParser(
        prog="wx42", description="微信 4.x 数据库解密 + 当前登录用户信息（仅本机本人数据）")
    p.add_argument("--data-dir", help="<xwechat_files>/<wxid>_xxxx")
    p.add_argument("--keys", help="keys.json 路径（默认 keys/<wxid>.json）")
    sub = p.add_subparsers(dest="cmd", required=True)

    s = sub.add_parser("info", help="环境/账号/库数/密钥状态")
    s.set_defaults(func=cmd_info)

    s = sub.add_parser("key", help="抓密钥：重启微信，在登录窗口内短时 hook")
    s.add_argument("--seconds", type=float, default=240)
    s.add_argument("--idle-stop", type=float, default=25,
                   help="首次命中后多久无新增就收工（默认 25s）")
    s.add_argument("--attach", action="store_true", help="不重启，只附着当前进程抓一次")
    s.set_defaults(func=cmd_key)

    s = sub.add_parser("decrypt", help="用缓存密钥解密全部库（含 -wal）")
    s.add_argument("-o", "--out", default="decrypted")
    s.add_argument("--no-wal", action="store_true", help="不合并 -wal 的最新页")
    s.set_defaults(func=cmd_decrypt)

    s = sub.add_parser("profile", help="读当前登录用户信息")
    s.add_argument("--dec-dir", default="decrypted")
    s.add_argument("--wxid")
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_profile)

    a = p.parse_args(argv)
    try:
        return a.func(a) or 0
    except KeyboardInterrupt:
        print("\n中断")
        return 130


if __name__ == "__main__":
    sys.exit(main())
