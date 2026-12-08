"""Optional smoke tests for a VTFS mount in a disposable VM.

Run with:
    VTFS_MOUNTPOINT=/mnt/vt python3 -m unittest discover \
        -s test -p 'test_mounted.py' -v
"""

import os
import pathlib
import shutil
import tempfile
import unittest


def is_vtfs_mount(mountpoint):
    target = str(mountpoint.resolve())
    try:
        with open("/proc/mounts", encoding="utf-8") as mounts:
            for line in mounts:
                fields = line.split()
                if len(fields) >= 3:
                    mounted_path = fields[1].replace("\\040", " ")
                    if mounted_path == target and fields[2] == "vtfs":
                        return True
    except OSError:
        return False
    return False


class TestMountedVTFS(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        configured_path = os.environ.get("VTFS_MOUNTPOINT")
        if not configured_path:
            raise unittest.SkipTest("set VTFS_MOUNTPOINT to a mounted VTFS path")

        cls.mountpoint = pathlib.Path(configured_path).resolve()
        if not cls.mountpoint.is_dir() or not is_vtfs_mount(cls.mountpoint):
            raise unittest.SkipTest("VTFS_MOUNTPOINT is not mounted as type vtfs")

    def setUp(self):
        self.test_dir = pathlib.Path(
            tempfile.mkdtemp(prefix="vtfs-test-", dir=self.mountpoint)
        )

    def tearDown(self):
        if self.test_dir.exists():
            shutil.rmtree(self.test_dir)

    def test_create_write_read_list_and_remove(self):
        path = self.test_dir / "sample.txt"
        content = b"VTFS smoke test\x00\xff"

        path.write_bytes(content)
        self.assertIn(path.name, os.listdir(self.test_dir))
        self.assertEqual(path.read_bytes(), content)

        path.unlink()
        self.assertFalse(path.exists())

    def test_create_and_remove_directory(self):
        directory = self.test_dir / "nested"
        directory.mkdir()
        self.assertIn(directory.name, os.listdir(self.test_dir))

        child = directory / "child"
        child.write_bytes(b"not empty")
        with self.assertRaises(OSError):
            directory.rmdir()
        child.unlink()

        directory.rmdir()
        self.assertFalse(directory.exists())

    def test_hard_link_shares_data_and_survives_first_unlink(self):
        original = self.test_dir / "original"
        alias = self.test_dir / "alias"
        original.write_bytes(b"shared inode")

        os.link(original, alias)
        self.assertEqual(original.stat().st_ino, alias.stat().st_ino)
        descriptor = os.open(alias, os.O_WRONLY)
        try:
            os.write(descriptor, b"updated through alias")
        finally:
            os.close(descriptor)
        self.assertEqual(original.read_bytes(), b"updated through alias")

        original.unlink()
        self.assertEqual(alias.read_bytes(), b"updated through alias")
        alias.unlink()


if __name__ == "__main__":
    unittest.main()
