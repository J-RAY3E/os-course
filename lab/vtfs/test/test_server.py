"""HTTP API regression tests using an isolated SQLite database."""

import importlib.util
import os
import pathlib
import struct
import sys
import tempfile
import types
import unittest
import urllib.parse
import uuid
from unittest.mock import patch


PROJECT_ROOT = pathlib.Path(__file__).resolve().parents[1]
SERVER_PATH = PROJECT_ROOT / "server" / "server.py"
_temporary_database = tempfile.TemporaryDirectory(prefix="vtfs-tests-")
_environment = {
    name: os.environ.get(name)
    for name in ("DATABASE_URL", "VTFS_DB_PATH")
}
os.environ["DATABASE_URL"] = ""
os.environ["VTFS_DB_PATH"] = str(
    pathlib.Path(_temporary_database.name) / "vtfs-test.db"
)

_spec = importlib.util.spec_from_file_location("vtfs_server_under_test", SERVER_PATH)
vtfs_server = importlib.util.module_from_spec(_spec)
sys.modules[_spec.name] = vtfs_server
_spec.loader.exec_module(vtfs_server)


class TestServerHTTPAPI(unittest.TestCase):
    @classmethod
    def tearDownClass(cls):
        vtfs_server.conn.commit()
        vtfs_server.conn.conn.close()
        sys.modules.pop(_spec.name, None)
        for name, value in _environment.items():
            if value is None:
                os.environ.pop(name, None)
            else:
                os.environ[name] = value
        _temporary_database.cleanup()

    def setUp(self):
        self.token = "test-{}".format(uuid.uuid4().hex)

    def call_api(self, method, **params):
        query = urllib.parse.urlencode({"token": self.token, **params})
        request = types.SimpleNamespace(
            path="/api/{}?{}".format(method, query),
            headers={},
            client_address=("127.0.0.1", 0),
            status=None,
            body=None,
        )

        def capture_response(body, ctype="application/octet-stream", code=200):
            request.status = code
            request.body = body

        request.send_bytes = capture_response
        with patch.object(vtfs_server, "log_line", lambda message: None):
            vtfs_server.Handler.do_GET(request)
        self.assertEqual(request.status, 200)
        body = request.body
        self.assertGreaterEqual(len(body), 8, "API response must include int64 code")
        return struct.unpack_from("<q", body)[0], body[8:]

    def create_file(self, name="file", parent=vtfs_server.ROOT_INO):
        code, payload = self.call_api(
            "create", parent=parent, name=name, mode=vtfs_server.MODE_REG
        )
        self.assertEqual(code, vtfs_server.OK)
        return struct.unpack("<Q", payload)[0]

    def test_create_lookup_and_list(self):
        name = "file & notes"
        ino = self.create_file(name)

        code, lookup = self.call_api("lookup", parent=1000, name=name)
        self.assertEqual(code, vtfs_server.OK)
        self.assertEqual(struct.unpack("<QQQ", lookup), (ino, vtfs_server.MODE_REG, 0))

        code, listing = self.call_api("list", parent=1000)
        self.assertEqual(code, vtfs_server.OK)
        listed_ino, mode, name_size = struct.unpack_from("<QQQ", listing)
        listed_name = listing[24 : 24 + name_size].decode("latin-1")
        self.assertEqual((listed_ino, mode, listed_name), (ino, vtfs_server.MODE_REG, name))

    def test_write_read_round_trip_and_sparse_offset(self):
        ino = self.create_file()
        initial = b"abcdef"
        code, _ = self.call_api(
            "write", ino=ino, offset=0, len=len(initial), data=initial.hex()
        )
        self.assertEqual(code, vtfs_server.OK)

        replacement = b"\x00\xff"
        code, _ = self.call_api(
            "write", ino=ino, offset=2, len=len(replacement), data=replacement.hex()
        )
        self.assertEqual(code, vtfs_server.OK)
        code, _ = self.call_api("write", ino=ino, offset=8, len=1, data=b"Z".hex())
        self.assertEqual(code, vtfs_server.OK)

        code, content = self.call_api("read", ino=ino, offset=0, len=16)
        self.assertEqual(code, vtfs_server.OK)
        self.assertEqual(content, b"ab\x00\xffef\x00\x00Z")

    def test_hard_link_keeps_inode_until_last_name_is_removed(self):
        ino = self.create_file("original")
        code, linked_ino = self.call_api(
            "link", parent=1000, name="alias", old_ino=ino
        )
        self.assertEqual(code, vtfs_server.OK)
        self.assertEqual(struct.unpack("<Q", linked_ino)[0], ino)

        data = b"shared data"
        self.call_api("write", ino=ino, offset=0, len=len(data), data=data.hex())
        code, alias_data = self.call_api("read", ino=ino, offset=0, len=len(data))
        self.assertEqual((code, alias_data), (vtfs_server.OK, data))

        code, _ = self.call_api("unlink", parent=1000, name="original")
        self.assertEqual(code, vtfs_server.OK)
        code, alias = self.call_api("lookup", parent=1000, name="alias")
        self.assertEqual(code, vtfs_server.OK)
        self.assertEqual(struct.unpack("<QQQ", alias)[0], ino)

        code, _ = self.call_api("unlink", parent=1000, name="alias")
        self.assertEqual(code, vtfs_server.OK)
        code, _ = self.call_api("lookup", parent=1000, name="alias")
        self.assertEqual(code, vtfs_server.ENOENT)

    def test_directory_must_be_empty_before_removal(self):
        code, payload = self.call_api("mkdir", parent=1000, name="directory")
        self.assertEqual(code, vtfs_server.OK)
        directory_ino = struct.unpack("<Q", payload)[0]
        self.create_file("child", parent=directory_ino)

        code, _ = self.call_api("rmdir", parent=1000, name="directory")
        self.assertEqual(code, vtfs_server.ENOTEMPTY)

        code, _ = self.call_api("unlink", parent=directory_ino, name="child")
        self.assertEqual(code, vtfs_server.OK)
        code, _ = self.call_api("rmdir", parent=1000, name="directory")
        self.assertEqual(code, vtfs_server.OK)

    def test_duplicate_names_and_invalid_parents_return_errors(self):
        self.create_file("duplicate")
        code, _ = self.call_api(
            "create", parent=1000, name="duplicate", mode=vtfs_server.MODE_REG
        )
        self.assertEqual(code, vtfs_server.EEXIST)

        code, _ = self.call_api(
            "create", parent=9999, name="orphan", mode=vtfs_server.MODE_REG
        )
        self.assertEqual(code, vtfs_server.ENOTDIR)


if __name__ == "__main__":
    unittest.main()
