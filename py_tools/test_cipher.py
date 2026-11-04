# -*- coding: utf-8 -*-
"""合成库验证：page1 判据、页解密、WAL 帧合并。不依赖真实微信数据。

    cd py_tools && python test_cipher.py
"""
import os
import struct
import tempfile
import unittest

from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

import cipher

PAGE = cipher.PAGE
KEY = bytes(range(32))
SALT = b"\xA5" * 16


def _encrypt(key, iv, data):
    e = Cipher(algorithms.AES(key), modes.CBC(iv)).encryptor()
    return e.update(data) + e.finalize()


def make_page(kind=13, payload=b""):
    page = bytearray(PAGE)
    page[0] = kind
    page[3:5] = b"\x00\x01"
    if payload:
        page[8:8 + len(payload)] = payload
    return bytes(page)


def make_page1(payload=b""):
    page = bytearray(PAGE)
    page[0:16] = cipher.SQLITE_HDR
    page[16:24] = cipher.KNOWN_PT
    if payload:
        page[100:100 + len(payload)] = payload
    return bytes(page)


def encrypt_db(pages, key=KEY):
    """salt(16) + 每页(ct + iv + 64B HMAC 占位)。"""
    out = bytearray(SALT)
    for i, page in enumerate(pages):
        iv = bytes([i + 1]) * 16
        body = page[16:cipher.IV_OFF] if i == 0 else page[0:cipher.IV_OFF]
        out += _encrypt(key, iv, body) + iv + b"\x00" * 64
    return bytes(out)


def encrypt_wal(frames, key=KEY):
    header = struct.pack(">IIIIIIII", cipher.WAL_MAGIC[0], 3007000, PAGE,
                         1, 0x11223344, 0x55667788, 0, 0)
    out = bytearray(header)
    for pgno, page in frames:
        iv = bytes([pgno & 0xFF]) * 16
        ct = _encrypt(key, iv, page[0:cipher.IV_OFF])
        out += struct.pack(">IIIIII", pgno, 0, 0x11223344, 0x55667788, 0, 0)
        out += ct + iv + b"\x00" * 64
    return bytes(out)


class CipherTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix="wx42test_")
        self.src = os.path.join(self.tmp, "demo.db")
        self.dst = os.path.join(self.tmp, "out", "demo.db")

    def tearDown(self):
        for root, dirs, files in os.walk(self.tmp, topdown=False):
            for f in files:
                os.remove(os.path.join(root, f))
            for d in dirs:
                os.rmdir(os.path.join(root, d))
        os.rmdir(self.tmp)

    def test_page1_judge(self):
        head = encrypt_db([make_page1()])[:PAGE]
        self.assertTrue(cipher.page1_ok(KEY, head))
        self.assertFalse(cipher.page1_ok(b"\x00" * 32, head))

    def test_decrypt_roundtrip(self):
        pages = [make_page1(b"hello"), make_page(13, b"second"), make_page(5, b"third")]
        with open(self.src, "wb") as f:
            f.write(encrypt_db(pages))
        stat = cipher.decrypt_database(self.src, self.dst, KEY, with_wal=False)
        self.assertEqual(stat["pages"], 3)

        with open(self.dst, "rb") as f:
            out = f.read()
        self.assertEqual(len(out), 3 * PAGE)
        self.assertEqual(out[0:16], cipher.SQLITE_HDR)
        self.assertEqual(out[16:24], cipher.KNOWN_PT)
        self.assertEqual(out[100:105], b"hello")
        self.assertEqual(out[PAGE:PAGE + 5], pages[1][:5])
        self.assertEqual(out[2 * PAGE:2 * PAGE + 5], pages[2][:5])
        self.assertEqual(out[PAGE - 80:PAGE], b"\x00" * 80)   # 保留区必须补零

    def test_decrypt_rejects_wrong_key(self):
        with open(self.src, "wb") as f:
            f.write(encrypt_db([make_page1()]))
        with self.assertRaises(cipher.DecryptError):
            cipher.decrypt_database(self.src, self.dst, b"\x01" * 32, with_wal=False)

    def test_wal_overrides_pages(self):
        pages = [make_page1(b"base"), make_page(13, b"old"), make_page(13, b"keep")]
        with open(self.src, "wb") as f:
            f.write(encrypt_db(pages))
        with open(self.src + "-wal", "wb") as f:
            f.write(encrypt_wal([(2, make_page(13, b"new-from-wal"))]))

        stat = cipher.decrypt_database(self.src, self.dst, KEY, with_wal=True)
        self.assertEqual((stat["wal_frames"], stat["wal_pages"]), (1, 1))
        with open(self.dst, "rb") as f:
            out = f.read()
        self.assertEqual(out[PAGE + 8:PAGE + 20], b"new-from-wal")
        self.assertEqual(out[2 * PAGE + 8:2 * PAGE + 12], b"keep")

    def test_bad_wal_is_tolerated(self):
        with open(self.src, "wb") as f:
            f.write(encrypt_db([make_page1(), make_page()]))
        with open(self.src + "-wal", "wb") as f:
            f.write(b"\x00" * 32 + b"\x00" * 4120)
        stat = cipher.decrypt_database(self.src, self.dst, KEY, with_wal=True)
        self.assertIsNotNone(stat["wal_error"])
        self.assertEqual((stat["pages"], stat["wal_pages"]), (2, 0))


if __name__ == "__main__":
    unittest.main(verbosity=2)
