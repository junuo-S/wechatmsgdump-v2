# -*- coding: utf-8 -*-
"""发现微信进程、数据目录、账号与库清单。"""
import glob
import os
import re

DB_SUBDIR = "db_storage"
_VER_RE = re.compile(r"^\d+\.\d+\.\d+\.\d+$")


def processes():
    """[(pid, create_time)]，按启动时间排序。"""
    import psutil
    out = []
    for p in psutil.process_iter(["pid", "name", "create_time"]):
        if (p.info["name"] or "").lower() in ("weixin.exe", "wechat.exe"):
            out.append((p.info["pid"], p.info["create_time"] or 0))
    out.sort(key=lambda x: x[1])
    return out


def db_handles(pid):
    import psutil
    try:
        return sum(1 for f in psutil.Process(pid).open_files()
                   if DB_SUBDIR in f.path and f.path.lower().endswith(".db"))
    except Exception:
        return 0


def main_process():
    """哪个 Weixin.exe 真正持有库句柄（其余是辅助进程，没有 key）。"""
    best = None
    for pid, _ct in processes():
        n = db_handles(pid)
        if best is None or n > best[1]:
            best = (pid, n)
    if not best:
        return None
    return {"pid": best[0], "db_handles": best[1], "all": [p for p, _ in processes()]}


def data_dir_from_process(pid):
    import psutil
    try:
        files = [f.path for f in psutil.Process(pid).open_files()]
    except Exception:
        return None
    for path in files:
        if DB_SUBDIR in path and path.lower().endswith(".db"):
            return path.split("\\" + DB_SUBDIR + "\\")[0]
    return None


def guess_data_dirs():
    pats = []
    for drive in ("C:", "D:", "E:", "F:"):
        pats += [drive + "\\xwechat_files\\*",
                 drive + "\\Documents\\xwechat_files\\*",
                 drive + "\\*\\Documents\\xwechat_files\\*"]
    out = []
    for p in pats:
        for d in glob.glob(p):
            if os.path.isdir(os.path.join(d, DB_SUBDIR)) and d not in out:
                out.append(d)
    return out


def resolve_data_dir(explicit=None, pid=None):
    if explicit:
        return os.path.abspath(explicit)
    if pid:
        d = data_dir_from_process(pid)
        if d:
            return d
    cands = guess_data_dirs()
    if not cands:
        return None
    cands.sort(key=lambda d: os.path.getmtime(os.path.join(d, DB_SUBDIR)), reverse=True)
    return cands[0]


def account_wxid(data_dir):
    """<wxid>_<4hex> -> <wxid>。"""
    name = os.path.basename(data_dir.rstrip("\\/"))
    m = re.match(r"^(.*)_([0-9a-fA-F]{4})$", name)
    return m.group(1) if m else name


def collect_dbs(data_dir):
    root = os.path.join(data_dir, DB_SUBDIR)
    return sorted(glob.glob(os.path.join(root, "**", "*.db"), recursive=True))


def install_dirs():
    """含 Weixin.dll 的安装目录（含 <安装>/<版本>/ 这类布局）。"""
    out = set()
    for base in (os.environ.get("ProgramFiles", r"C:\Program Files"),
                 os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"),
                 r"C:\software", r"D:\software"):
        for cand in (os.path.join(base, "Tencent", "Weixin"), os.path.join(base, "Weixin")):
            if os.path.exists(os.path.join(cand, "Weixin.dll")):
                out.add(cand)
            for dll in glob.glob(os.path.join(cand, "*", "Weixin.dll")):
                out.add(os.path.dirname(dll))
    return sorted(out)


def version():
    for d in install_dirs():
        name = os.path.basename(d.rstrip("\\/"))
        if _VER_RE.match(name):
            return name
    return ""
