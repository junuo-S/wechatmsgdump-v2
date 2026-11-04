# -*- coding: utf-8 -*-
"""抓密钥：重启微信，在"登录 → 打开库"的窗口内短时 hook AES_set_encrypt_key。

约束：hook 只在启动窗口内存在；抓满 / 首次命中后 25 s 无新增 / 超时 都立即 detach。

原理：key 不驻留内存（见 docs），只在打开库时作为 AES 初始化参数出现；每个库
key 固定不变，抓到一次写 keys.json 即可长期离线解密。库被微信重建时旧 key 会失效，
新 key 会覆盖旧值。
"""
import json
import os
import subprocess
import time

import cipher
import locate

# Weixin.dll 中 AES_set_encrypt_key 的字节特征（4.2.0.9 命中 1 处）
AES_SIG = ("48 83 ec 08 48 c7 c0 ff ff ff ff 48 85 c9 0f 84 ?? ?? ?? ?? "
           "4d 85 c0 0f 84")

HOOK_JS = r"""
(function () {
  let mod = null;
  for (let i = 0; i < 200 && !mod; i++) {        // 进程可能刚起，DLL 还没加载
    try {
      for (const m of Process.enumerateModules()) {
        const n = (m.name || "").toLowerCase();
        if (n === "weixin.dll" || n === "wechatwin.dll") { mod = m; break; }
      }
    } catch (e) {}
    if (!mod) { try { Thread.sleep(0.1); } catch (e) { break; } }
  }
  if (!mod) { send({ t: "err", msg: "Weixin.dll 未加载" }); return; }

  let hits = [];
  try {
    hits = Memory.scanSync(mod.base, mod.size,
      "48 83 ec 08 48 c7 c0 ff ff ff ff 48 85 c9 0f 84 ?? ?? ?? ?? 4d 85 c0 0f 84");
  } catch (e) { send({ t: "err", msg: "扫描失败: " + e }); }
  send({ t: "ready", hits: hits.length });

  const seen = {};
  for (const h of hits) {
    try {
      Interceptor.attach(h.address, {
        onEnter(args) {
          try {
            const bits = args[1].toInt32();
            if (bits !== 256 && bits !== 128 && bits !== 192) return;
            const raw = args[0].readByteArray(bits / 8);
            if (!raw) return;
            const u = new Uint8Array(raw);
            let s = "";
            for (let i = 0; i < u.length; i++) s += (u[i] + 0x100).toString(16).slice(1);
            if (seen[s]) return;                 // 回调里只去重+上报，不做重活
            seen[s] = 1;
            send({ t: "key", hex: s });
          } catch (e) {}
        }
      });
    } catch (e) { send({ t: "err", msg: "hook 失败: " + e }); }
  }
})();
"""


class KeyStore:
    """keys.json（兼容旧版扁平格式），增量合并。"""

    def __init__(self, path, wxid=""):
        self.path, self.wxid = path, wxid
        self.keys = {}
        try:
            with open(path, encoding="utf-8") as f:
                obj = json.load(f)
            if isinstance(obj.get("keys"), dict):
                self.keys = dict(obj["keys"])
                self.wxid = obj.get("wxid", wxid)
            elif isinstance(obj, dict):
                self.keys = {k: v for k, v in obj.items() if isinstance(v, str)}
        except Exception:
            pass

    def save(self):
        os.makedirs(os.path.dirname(os.path.abspath(self.path)) or ".", exist_ok=True)
        tmp = self.path + ".tmp"
        with open(tmp, "w", encoding="utf-8") as f:
            json.dump({"wxid": self.wxid, "version": locate.version(),
                       "updated": time.strftime("%Y-%m-%d %H:%M:%S"),
                       "keys": self.keys}, f, ensure_ascii=False, indent=1, sort_keys=True)
        os.replace(tmp, self.path)


class Harvester:
    def __init__(self, data_dir, store, verbose=True):
        import frida

        self.frida, self.store, self.verbose = frida, store, verbose
        self.sessions = {}
        self.tried = set()
        self.data_dir = data_dir
        self.root = os.path.join(data_dir, locate.DB_SUBDIR)
        self.pages = {p: cipher.read_head(p) for p in locate.collect_dbs(data_dir)}
        self.pages = {p: h for p, h in self.pages.items() if h}
        self.total = len(self.pages)

    def attach(self, pid):
        if pid in self.sessions:
            return True
        try:
            sess = self.frida.attach(pid)
            script = sess.create_script(HOOK_JS)
            script.on("message", self._on_message)
            script.load()
            self.sessions[pid] = (sess, script)
        except Exception as e:
            if self.verbose:
                print("  附着 pid=%d 失败: %s" % (pid, e))
            return False
        if self.verbose:
            print("  附着 pid=%d" % pid)
        return True

    def detach_all(self):
        for sess, _ in list(self.sessions.values()):
            try:
                sess.detach()
            except Exception:
                pass
        n, self.sessions = len(self.sessions), {}
        if self.verbose and n:
            print("  已摘除 %d 个进程的 hook" % n)

    def _on_message(self, msg, _data):
        p = msg.get("payload") or {}
        t = p.get("t")
        if t == "ready" and self.verbose:
            print("  Weixin.dll 特征码命中 %d 处" % p.get("hits", 0))
        elif t == "key":
            self._on_key(p.get("hex", ""))
        elif t == "err" and self.verbose:
            print("  JS:", p.get("msg"))

    def _on_key(self, hexkey):
        if len(hexkey) != 64 or hexkey in self.tried:
            return
        self.tried.add(hexkey)
        key, new = bytes.fromhex(hexkey), 0
        for path, head in self.pages.items():
            rel = os.path.relpath(path, self.root)
            old = self.store.keys.get(rel)
            if old and cipher.page1_ok(bytes.fromhex(old), head):
                continue                      # 已有有效 key
            if cipher.page1_ok(key, head):     # 新库，或旧 key 失效（库被重建）
                self.store.keys[rel] = hexkey
                new += 1
                if self.verbose:
                    print("  %s %-36s %s" % ("~" if old else "+", rel, hexkey))
        if new:
            self.store.save()

    def complete(self):
        return cipher.valid_key_count(self.data_dir, self.store.keys) >= self.total


# ------------------------------------------------------------------ 进程控制

def find_exe():
    for d in locate.install_dirs():
        for cand in (os.path.join(d, "Weixin.exe"),
                     os.path.join(os.path.dirname(d.rstrip("\\/")), "Weixin.exe")):
            if os.path.exists(cand):
                return cand
    return None


def kill_weixin(wait=10.0):
    import psutil
    for pid, _ in locate.processes():
        try:
            psutil.Process(pid).terminate()
        except Exception:
            pass
    t0 = time.time()
    while time.time() - t0 < wait and locate.processes():
        time.sleep(0.3)
    for pid, _ in locate.processes():
        try:
            psutil.Process(pid).kill()
        except Exception:
            pass


def start_weixin():
    exe = find_exe()
    if not exe:
        raise SystemExit("找不到 Weixin.exe，可用 --attach 只附着当前进程")
    # WMI 启动：脱离本进程 Job Object，脚本退出不会带走微信
    subprocess.run(["powershell", "-NoProfile", "-Command",
                    "Invoke-CimMethod -ClassName Win32_Process -MethodName Create "
                    "-Arguments @{CommandLine='\"%s\"'} | Out-Null" % exe],
                   capture_output=True)
    return exe


def harvest(data_dir, keys_path, restart=True, seconds=240.0, idle_stop=25.0, verbose=True):
    """restart=True 重启微信再抓；False 附着当前进程（只做一次短时窗口）。"""
    wxid = locate.account_wxid(data_dir)
    store = KeyStore(keys_path, wxid=wxid)
    h = Harvester(data_dir, store, verbose=verbose)
    if verbose:
        print("账号 %s，库 %d，已缓存 %d" % (wxid, h.total, len(store.keys)))
    if restart:
        if verbose:
            print("关闭并重启微信（若需登录请在手机上确认）…")
        kill_weixin()
        start_weixin()

    base, seen, last_new, t0, last_report = len(store.keys), len(store.keys), 0.0, time.time(), 0.0
    known = set()
    try:
        while time.time() - t0 < seconds:
            for pid, _ct in locate.processes():
                if pid not in known and h.attach(pid):
                    known.add(pid)
            if h.complete():
                break
            if len(store.keys) > seen:
                seen, last_new = len(store.keys), time.time()
            elif seen > base and time.time() - last_new > idle_stop:
                if verbose:
                    print("  首次命中后 %.0fs 无新增（剩余为懒加载库），收工" % idle_stop)
                break
            if verbose and time.time() - last_report >= 5:
                last_report = time.time()
                print("  [%4.0fs] 进程 %d 候选 %-5d 命中 %d/%d"
                      % (time.time() - t0, len(h.sessions), len(h.tried),
                         len(store.keys), h.total))
            time.sleep(0.25)
    finally:
        h.detach_all()
        store.save()
    if verbose:
        print("命中 %d/%d -> %s" % (len(store.keys), h.total, os.path.abspath(keys_path)))
    return store
