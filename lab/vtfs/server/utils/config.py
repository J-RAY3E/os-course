"""Configuration loaded from .env and protocol constants."""

import os
import re

SERVER_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def load_dotenv(path):
    """Load KEY=VALUE pairs from .env without external dependencies."""
    try:
        with open(path, encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith("#") or "=" not in line:
                    continue
                if line.startswith("export "):
                    line = line[len("export "):]
                key, val = line.split("=", 1)
                key, val = key.strip(), val.strip()
                if len(val) >= 2 and val[0] == val[-1] and val[0] in "'\"":
                    quote = val[0]
                    val = val[1:-1]
                    if quote == "'":
                        val = val.replace("'\\''", "'")
                else:
                    val = re.split(r"\s+#", val, maxsplit=1)[0].rstrip()
                # A variable already exported in the shell takes precedence.
                os.environ.setdefault(key, val)
    except FileNotFoundError:
        pass


load_dotenv(os.path.join(SERVER_DIR, ".env"))

HOST = os.environ.get("VTFS_HOST", "127.0.0.1")
PORT = int(os.environ.get("VTFS_PORT", "8080"))
DATABASE_URL = (os.environ.get("DATABASE_URL") or "").strip() or None
DB_PATH = os.environ.get("VTFS_DB_PATH", os.path.join(SERVER_DIR, "vtfs.db"))
USING_POSTGRES = bool(DATABASE_URL)

S_IFDIR = 0o040000
S_IFREG = 0o100000
MODE_DIR = S_IFDIR | 0o777
MODE_REG = S_IFREG | 0o777
ROOT_INO = 1000

OK = 0
EEXIST = 1
ENOENT = 2
EINVAL = 3
EISDIR = 5
ENOTDIR = 6
ENOTEMPTY = 7
