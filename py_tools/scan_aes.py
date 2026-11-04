# -*- coding: utf-8 -*-
"""内存里的 AES 密钥调度表指纹扫描（回答"库 key 是否驻留内存"）。

原理：OpenSSL/BoringSSL 的 AES_KEY 是 { uint32 rd_key[60]; int rounds; }，
前 32 字节就是原始 key，后 208 字节完全由它决定 → 可以用"32B + 自洽展开"当指纹扫。

用法:
    python scan_aes.py                  # 扫 AES-256，并逐个试解 page1
    python scan_aes.py --test           # 只做 FIPS-197 自检
    python scan_aes.py --all-sizes      # 128/192/256 都扫（对照用）
    python scan_aes.py --data-dir ...   # 指定账号目录
"""
from __future__ import annotations

import argparse
import ctypes
import glob
import os
import struct
import sys
import time

import numpy as np

import locate

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
MEM_COMMIT, MEM_PRIVATE = 0x1000, 0x20000
PAGE_NOACCESS, PAGE_GUARD = 0x01, 0x100

SBOX = np.array([
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16,
], dtype=np.uint8)
RCON = [0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1B, 0x36]

KNOWN_PT = bytes.fromhex("1000020250402020")
PAGE = 4096


# ------------------------------------------------------------------ 内存
class MBI(ctypes.Structure):
    _fields_ = [("BaseAddress", ctypes.c_void_p), ("AllocationBase", ctypes.c_void_p),
                ("AllocationProtect", ctypes.c_ulong), ("_a1", ctypes.c_ulong),
                ("RegionSize", ctypes.c_size_t), ("State", ctypes.c_ulong),
                ("Protect", ctypes.c_ulong), ("Type", ctypes.c_ulong),
                ("_a2", ctypes.c_ulong)]


def main_pid():
    import psutil
    best = (None, 0)
    for p in psutil.process_iter(["pid", "name"]):
        if (p.info["name"] or "").lower() != "weixin.exe":
            continue
        try:
            n = sum(1 for f in p.open_files() if "db_storage" in f.path)
        except Exception:
            n = 0
        if n > best[1]:
            best = (p.info["pid"], n)
    return best[0]


def regions(h):
    addr, mbi = 0, MBI()
    while addr < 0x7FFFFFFF0000:
        if not k32.VirtualQueryEx(h, ctypes.c_void_p(addr), ctypes.byref(mbi),
                                  ctypes.sizeof(mbi)):
            break
        base, size = mbi.BaseAddress or 0, mbi.RegionSize or 0
        if not size:
            break
        if mbi.State == MEM_COMMIT and mbi.Type == MEM_PRIVATE:
            prot = mbi.Protect or 0
            if not (prot & PAGE_NOACCESS) and not (prot & PAGE_GUARD):
                yield base, size
        addr = base + size


def read(h, addr, size):
    buf = ctypes.create_string_buffer(size)
    got = ctypes.c_size_t(0)
    if not k32.ReadProcessMemory(h, ctypes.c_void_p(addr), buf, size, ctypes.byref(got)):
        return b""
    return buf.raw[:got.value]


# ------------------------------------------------------------------ AES 展开
def _rot(w: int) -> int:
    return ((w << 8) | (w >> 24)) & 0xFFFFFFFF


def _sub(w: int) -> int:
    return ((int(SBOX[(w >> 24) & 0xFF]) << 24) | (int(SBOX[(w >> 16) & 0xFF]) << 16)
            | (int(SBOX[(w >> 8) & 0xFF]) << 8) | int(SBOX[w & 0xFF]))


def expand(nk: int, nr: int, key: bytes) -> bytes:
    w = list(struct.unpack(">%dI" % nk, key))
    for i in range(nk, 4 * (nr + 1)):
        t = w[i - 1]
        if i % nk == 0:
            t = _sub(_rot(t)) ^ (RCON[i // nk - 1] << 24)
        elif nk > 6 and i % nk == 4:
            t = _sub(t)
        w.append((w[i - nk] ^ t) & 0xFFFFFFFF)
    return struct.pack(">%dI" % (4 * (nr + 1)), *w)


def subword_vec(w):
    m = np.uint32(0xFF)
    b = [SBOX[((w >> np.uint32(s)) & m).astype(np.uint8)].astype(np.uint32)
         for s in (24, 16, 8, 0)]
    return (b[0] << np.uint32(24)) | (b[1] << np.uint32(16)) | (b[2] << np.uint32(8)) | b[3]


def vector_hits(arr):
    """找 w[8] == w[0]^SubWord(RotWord(w[7]))^Rcon 且 w[12] == w[4]^SubWord(w[11]) 的位置。"""
    arr = np.asarray(arr, dtype=np.uint32)      # 非本机字节序数组移位不可靠
    n = len(arr) - 16
    if n <= 0:
        return np.empty(0, dtype=np.int64)
    rot = ((arr[7:n + 7] << np.uint32(8)) | (arr[7:n + 7] >> np.uint32(24)))
    exp8 = arr[0:n] ^ subword_vec(rot) ^ np.uint32(0x01000000)
    idx = np.nonzero(exp8 == arr[8:n + 8])[0]
    if not len(idx):
        return idx
    m2 = (arr[4 + idx] ^ subword_vec(arr[11 + idx])) == arr[12 + idx]
    return idx[m2]


def scan(pid: int, nk: int, nr: int):
    size_bytes = 4 * (4 * (nr + 1))
    h = k32.OpenProcess(0x0410, False, pid)
    total, found = 0, []
    for base, size in regions(h):
        off = 0
        while off < size:
            chunk = min(64 * 1024 * 1024, size - off)
            buf = read(h, base + off, chunk)
            off += chunk
            if len(buf) < 80:
                continue
            total += len(buf)
            arr = np.frombuffer(buf[:len(buf) // 4 * 4], dtype=">u4").astype(np.uint32)
            for i in vector_hits(arr):
                start = int(i) * 4
                if start + size_bytes > len(buf):
                    continue
                cand = buf[start:start + size_bytes]
                key = cand[:4 * nk]
                if expand(nk, nr, key) == cand and key not in found:
                    found.append(key)
    k32.CloseHandle(h)
    return total, found


# ------------------------------------------------------------------ 校验
def page1s(data_dir):
    out = {}
    for p in glob.glob(os.path.join(data_dir, "db_storage", "**", "*.db"), recursive=True):
        try:
            with open(p, "rb") as f:
                d = f.read(PAGE)
        except OSError:
            continue
        if len(d) == PAGE:
            out[p] = d
    return out


def try_key(key, pages):
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
    hits = []
    for path, d in pages.items():
        dec = Cipher(algorithms.AES(key), modes.CBC(d[4016:4032])).decryptor()
        if dec.update(d[16:32])[:8] == KNOWN_PT:
            hits.append(path)
    return hits


def self_test() -> bool:
    key = bytes.fromhex("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f")
    sched = expand(8, 14, key)
    ok = struct.unpack(">60I", sched)[8] == 0xA573C29F
    buf = b"\xAA" * 40 + sched + b"\xBB" * 40
    hit = any(int(i) * 4 == 40 for i in vector_hits(np.frombuffer(buf, dtype=">u4")))
    print("自检 %s（FIPS-197 w[8]=a573c29f: %s，指纹命中: %s）"
          % ("PASS" if ok and hit else "FAIL", ok, hit))
    return ok and hit


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", type=int)
    ap.add_argument("--data-dir")
    ap.add_argument("--test", action="store_true", help="只做自检")
    ap.add_argument("--all-sizes", action="store_true", help="128/192/256 都扫")
    a = ap.parse_args()

    if not self_test():
        sys.exit(2)
    if a.test:
        return

    pid = a.pid or main_pid()
    if not pid:
        sys.exit("找不到持有库句柄的 Weixin.exe")
    data_dir = a.data_dir or locate.resolve_data_dir(None, pid)
    pages = page1s(data_dir) if data_dir else {}
    print("PID %d，库 %d 个" % (pid, len(pages)))

    for nk, nr, label in ([(8, 14, "AES-256")] if not a.all_sizes
                          else [(4, 10, "AES-128"), (6, 12, "AES-192"), (8, 14, "AES-256")]):
        t0 = time.time()
        total, found = scan(pid, nk, nr)
        print("%-8s 扫描 %.0f MB -> %d 个调度表（%.1fs）"
              % (label, total / 1e6, len(found), time.time() - t0))
        if label != "AES-256" or not pages:
            continue
        hit = {}
        for key in found:
            for path in try_key(key, pages):
                hit[path] = key.hex()
        print("  能解 page1 的：%d 个" % len(hit))
        for path, hexkey in hit.items():
            print("   *** %s -> %s" % (os.path.relpath(path, data_dir), hexkey))


if __name__ == "__main__":
    main()
