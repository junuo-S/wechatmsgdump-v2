# -*- coding: utf-8 -*-
"""数据文件格式探针：看各扩展名的头部与熵，判断哪些是密文、页布局是否变化。

用法:
    python probes/inspect_files.py --db-root "<账号目录>/db_storage"
"""
import argparse
import collections
import glob
import math
import os


def entropy(b):
    if not b:
        return 0.0
    c = collections.Counter(b)
    n = len(b)
    return -sum((v / n) * math.log2(v / n) for v in c.values())


def show(path, root, n=64):
    try:
        with open(path, "rb") as f:
            head = f.read(n)
            f.seek(0, 2)
            size = f.tell()
    except OSError as e:
        print("%-58s 读取失败: %s" % (os.path.relpath(path, root), e))
        return
    print("%-58s %9d  H=%.2f" % (os.path.relpath(path, root), size, entropy(head)))
    print("    hex:", head[:n].hex(" "))


def main():
    ap = argparse.ArgumentParser(description="看微信数据文件头部与熵")
    ap.add_argument("--db-root", required=True, help="db_storage 目录")
    ap.add_argument("--extra", nargs="*", default=["*.kvdb", "*.material", "*.mmkv"])
    a = ap.parse_args()
    root = os.path.abspath(a.db_root)
    if not os.path.isdir(root):
        raise SystemExit("目录不存在: %s" % root)

    for d in sorted({os.path.dirname(p) for p in
                     glob.glob(os.path.join(root, "**", "*.db"), recursive=True)}):
        for pat in ("*.db", "*-wal"):      # 每个子目录抽查一个库、一个 WAL
            for p in sorted(glob.glob(os.path.join(d, pat)))[:1]:
                show(p, root)

    for pat in a.extra:
        files = sorted(glob.glob(os.path.join(root, "**", pat), recursive=True))
        print("\n== %s：%d 个 ==" % (pat, len(files)))
        for p in files[:3]:
            show(p, root, 32)


if __name__ == "__main__":
    main()
