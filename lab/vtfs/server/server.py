#!/usr/bin/env python3
"""Minimal VTFS server (part 10) - stores data in PostgreSQL/Supabase.

Network contract, identical to ../source/http.c (vtfs_http_call):

    GET /api/<method>?token=<token>&<param>=<value>&...

    HTTP/1.1 200 OK
    Content-Length: N
    <int64 little-endian: 0 = OK, >0 = API error><N-8 bytes of payload>

Storage:
  * With DATABASE_URL (recommended, Supabase): psycopg3 -> PostgreSQL.
  * Without it: local SQLite (vtfs.db) for testing without credentials.

Run:
    cp .env.example .env       # then edit DATABASE_URL with the Supabase URI
    python3 server.py          # loads .env automatically
    python3 server.py --check  # only test the connection

The URI is copied verbatim from Supabase -> Project Settings -> Database ->
Connection string. Port 6543 is the transaction pooler: that is why the
connection uses prepare_threshold=None (prepared statements are not valid in
that mode).
"""

import datetime
import json
import os
import re
import sqlite3
import struct
import sys
import threading
import time
from collections import deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs


def load_dotenv(path):
    """Load .env on its own, with no external dependencies (KEY=VALUE)."""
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


load_dotenv(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".env"))

HOST = os.environ.get("VTFS_HOST", "127.0.0.1")
PORT = int(os.environ.get("VTFS_PORT", "8080"))
DATABASE_URL = os.environ.get("DATABASE_URL")
DB_PATH = os.environ.get(
    "VTFS_DB_PATH",
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "vtfs.db"),
)
ADMIN_TOKEN = os.environ.get("VTFS_ADMIN_TOKEN")
ALLOW_WRITE_QUERIES = os.environ.get("VTFS_ALLOW_WRITE_QUERIES") == "1"

LOG_BUFFER = deque(maxlen=500)
REQ_BUFFER = deque(maxlen=500)
LOG_SEQ = 0
REQ_SEQ = 0


def timestamp():
    return datetime.datetime.now().strftime("%H:%M:%S")


def log_line(text):
    global LOG_SEQ
    LOG_SEQ += 1
    line = f"[{timestamp()}] {text}"
    LOG_BUFFER.append({"id": LOG_SEQ, "time": timestamp(), "text": line})
    print(line, flush=True)


def decode_data(text, length):
    """Accept both formats used by the module: hex (bin2hex) and %XX."""
    if len(text) == 2 * length and all(
        c in "0123456789abcdefABCDEF" for c in text
    ):
        return bytes.fromhex(text)
    return text.encode("latin-1")[:length]


def jsonable(value):
    """Convert BLOB/BYTEA into something serializable as JSON."""
    if isinstance(value, (bytes, bytearray, memoryview)):
        b = bytes(value)
        return {"hex": b.hex(), "len": len(b)}
    try:
        json.dumps(value)
        return value
    except (TypeError, ValueError):
        return str(value)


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

USING_POSTGRES = bool(DATABASE_URL)


class _Cursor:

    def __init__(self, cur):
        self._cur = cur

    def fetchone(self):
        return self._cur.fetchone()

    def fetchall(self):
        return self._cur.fetchall()


class _Connection:

    def __init__(self, conn, postgres):
        self.conn = conn
        self.postgres = postgres

    def execute(self, sql, params=()):
        if self.postgres:
            sql = sql.replace("?", "%s")
        return _Cursor(self.conn.execute(sql, params))

    def commit(self):
        self.conn.commit()

    def rollback(self):
        self.conn.rollback()

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        if exc_type is None:
            self.conn.commit()
        else:
            self.conn.rollback()
        return False


if USING_POSTGRES:
    import psycopg
    from psycopg.rows import dict_row

    print("Storage: PostgreSQL/Supabase", flush=True)
    try:
        raw_pg = psycopg.connect(
            DATABASE_URL,
            row_factory=dict_row,
            prepare_threshold=None,
            connect_timeout=15,
            application_name="vtfs",
        )
    except Exception as exc:
        sys.stderr.write(
            "ERROR: could not connect to PostgreSQL/Supabase.\n"
            f"  {type(exc).__name__}: {exc}\n\n"
            "Check DATABASE_URL in .env. Copy it verbatim from:\n"
            "  Supabase -> Project Settings -> Database -> Connection string\n"
            "and replace [YOUR-PASSWORD]. If the password contains special\n"
            "characters (@ : / # ? & %), it must be percent-encoded.\n"
        )
        raise SystemExit(1)
    conn = _Connection(raw_pg, True)
    blob_type = "BYTEA"
else:
    print(f"Storage: local SQLite ({DB_PATH})", flush=True)
    raw = sqlite3.connect(DB_PATH, check_same_thread=False)
    raw.row_factory = sqlite3.Row
    raw.execute("PRAGMA journal_mode=WAL")
    conn = _Connection(raw, False)
    blob_type = "BLOB"

lock = threading.Lock()

DDL = [
    f"""CREATE TABLE IF NOT EXISTS inodes (
            token TEXT NOT NULL,
            ino   INTEGER NOT NULL,
            mode  INTEGER NOT NULL,
            size  INTEGER NOT NULL DEFAULT 0,
            nlink INTEGER NOT NULL DEFAULT 1,
            data  {blob_type} NOT NULL,
            PRIMARY KEY (token, ino)
        )""",
    """CREATE TABLE IF NOT EXISTS dentries (
            token  TEXT NOT NULL,
            parent INTEGER NOT NULL,
            name   TEXT NOT NULL,
            ino    INTEGER NOT NULL,
            PRIMARY KEY (token, parent, name)
        )""",
    """CREATE TABLE IF NOT EXISTS meta (
            token    TEXT PRIMARY KEY,
            next_ino INTEGER NOT NULL
        )""",
]

if USING_POSTGRES:
    with conn:
        for stmt in DDL:
            conn.execute(stmt)
else:
    conn.conn.executescript(";\n".join(DDL))


def _pg_connect():
    return psycopg.connect(
        DATABASE_URL,
        row_factory=dict_row,
        prepare_threshold=None,
        connect_timeout=15,
        application_name="vtfs",
    )


def _pg_setup(connection):
    with connection:
        for stmt in DDL:
            connection.execute(stmt)


def _reconnect_postgres():
    global conn
    old = conn
    try:
        old.conn.close()
    except Exception:
        pass
    new = _Connection(_pg_connect(), True)
    _pg_setup(new)
    conn = new
    log_line("PostgreSQL/Supabase: connection re-established")


def _is_connection_lost(exc):
    if not USING_POSTGRES:
        return False
    if isinstance(exc, (psycopg.OperationalError, psycopg.InterfaceError)):
        return True
    msg = str(exc).lower()
    return any(s in msg for s in (
        "connection is closed",
        "connection already closed",
        "server closed the connection",
        "terminating connection",
        "connection reset",
        "broken pipe",
        "ssl connection has been closed",
        "could not receive data from server",
        "no connection to server",
    ))


def _run_api(tok, method, q):
    if USING_POSTGRES and (conn.conn.closed or conn.conn.broken):
        _reconnect_postgres()
    ensure_token(tok)
    code, payload = METHODS[method](tok, q)
    conn.commit()
    return code, payload


def api_call(tok, method, q):
    try:
        return _run_api(tok, method, q)
    except Exception as exc:
        try:
            conn.rollback()
        except Exception:
            pass
        if not _is_connection_lost(exc):
            raise
        log_line(f"PostgreSQL/Supabase disconnected ({exc}); reconnecting")
        _reconnect_postgres()
        return _run_api(tok, method, q)


def p(q, name, default=""):
    return q.get(name, [default])[0]


def pi(q, name, default=None):
    try:
        return int(p(q, name))
    except (ValueError, TypeError):
        return default


def ensure_token(tok):
    if conn.execute("SELECT 1 FROM meta WHERE token=?", (tok,)).fetchone() is None:
        with conn:
            conn.execute("INSERT INTO meta VALUES (?, ?)", (tok, 101))
            conn.execute(
                "INSERT INTO inodes(token,ino,mode,size,nlink,data) "
                "VALUES (?,?,?,0,1,?)",
                (tok, ROOT_INO, MODE_DIR, b""),
            )


def get_inode(tok, ino):
    return conn.execute(
        "SELECT * FROM inodes WHERE token=? AND ino=?", (tok, ino)
    ).fetchone()


def get_dentry(tok, parent, name):
    return conn.execute(
        "SELECT * FROM dentries WHERE token=? AND parent=? AND name=?",
        (tok, parent, name),
    ).fetchone()


def alloc_ino(tok):
    row = conn.execute("SELECT next_ino FROM meta WHERE token=?", (tok,)).fetchone()
    ino = row["next_ino"]
    conn.execute("UPDATE meta SET next_ino=? WHERE token=?", (ino + 1, tok))
    return ino


def is_dir(inode):
    return inode is not None and (inode["mode"] & 0o170000) == S_IFDIR


def is_reg(inode):
    return inode is not None and (inode["mode"] & 0o170000) == S_IFREG


def m_list(tok, q):
    parent = pi(q, "parent")
    if not is_dir(get_inode(tok, parent)):
        return ENOTDIR, b""
    rows = conn.execute(
        "SELECT d.ino, i.mode, i.size, d.name FROM dentries d "
        "JOIN inodes i ON i.token=d.token AND i.ino=d.ino "
        "WHERE d.token=? AND d.parent=? ORDER BY d.ino",
        (tok, parent),
    ).fetchall()

    payload = bytearray()
    for r in rows:
        nb = r["name"].encode("latin-1")
        payload += struct.pack("<QQQ", r["ino"], r["mode"], len(nb)) + nb
    return OK, bytes(payload)


def m_lookup(tok, q):
    parent, name = pi(q, "parent"), p(q, "name")
    d = get_dentry(tok, parent, name)
    if d is None:
        return ENOENT, b""
    i = get_inode(tok, d["ino"])
    if i is None:
        return ENOENT, b""
    return OK, struct.pack("<QQQ", i["ino"], i["mode"], i["size"])


def m_create(tok, q):
    parent, name = pi(q, "parent"), p(q, "name")
    if not is_dir(get_inode(tok, parent)):
        return ENOTDIR, b""
    if get_dentry(tok, parent, name):
        return EEXIST, b""
    mode = pi(q, "mode", MODE_REG)
    ino = alloc_ino(tok)
    with conn:
        conn.execute(
            "INSERT INTO inodes(token,ino,mode,size,nlink,data) VALUES (?,?,?,0,1,?)",
            (tok, ino, mode, b""),
        )
        conn.execute(
            "INSERT INTO dentries(token,parent,name,ino) VALUES (?,?,?,?)",
            (tok, parent, name, ino),
        )
    return OK, struct.pack("<Q", ino)


def m_mkdir(tok, q):
    code, payload = m_create(tok, q)
    if code == OK:
        ino = struct.unpack("<Q", payload)[0]
        with conn:
            conn.execute(
                "UPDATE inodes SET mode=? WHERE token=? AND ino=?",
                (MODE_DIR, tok, ino),
            )
    return code, payload


def m_unlink(tok, q):
    parent, name = pi(q, "parent"), p(q, "name")
    d = get_dentry(tok, parent, name)
    if d is None:
        return ENOENT, b""
    i = get_inode(tok, d["ino"])
    if is_dir(i):
        return EISDIR, b""
    with conn:
        conn.execute(
            "DELETE FROM dentries WHERE token=? AND parent=? AND name=?",
            (tok, parent, name),
        )
        if i["nlink"] <= 1:
            conn.execute("DELETE FROM inodes WHERE token=? AND ino=?", (tok, d["ino"]))
        else:
            conn.execute(
                "UPDATE inodes SET nlink=nlink-1 WHERE token=? AND ino=?",
                (tok, d["ino"]),
            )
    return OK, b""


def m_rmdir(tok, q):
    parent, name = pi(q, "parent"), p(q, "name")
    d = get_dentry(tok, parent, name)
    if d is None:
        return ENOENT, b""
    if not is_dir(get_inode(tok, d["ino"])):
        return ENOTDIR, b""
    if conn.execute(
        "SELECT 1 FROM dentries WHERE token=? AND parent=? LIMIT 1", (tok, d["ino"])
    ).fetchone():
        return ENOTEMPTY, b""
    with conn:
        conn.execute(
            "DELETE FROM dentries WHERE token=? AND parent=? AND name=?",
            (tok, parent, name),
        )
        conn.execute("DELETE FROM inodes WHERE token=? AND ino=?", (tok, d["ino"]))
    return OK, b""


def m_write(tok, q):
    ino, off, length = pi(q, "ino"), pi(q, "offset", 0), pi(q, "len", 0)
    i = get_inode(tok, ino)
    if not is_reg(i):
        return ENOENT, b""

    blob = decode_data(p(q, "data"), length)
    blob += b"\0" * (length - len(blob))
    old = bytes(i["data"])
    if off > len(old):
        old += b"\0" * (off - len(old))
    new = old[:off] + blob + old[off + length:]
    with conn:
        conn.execute(
            "UPDATE inodes SET data=?, size=? WHERE token=? AND ino=?",
            (new, len(new), tok, ino),
        )
    return OK, b""


def m_read(tok, q):
    ino, off, length = pi(q, "ino"), pi(q, "offset", 0), pi(q, "len", 0)
    i = get_inode(tok, ino)
    if not is_reg(i):
        return ENOENT, b""
    return OK, bytes(i["data"])[off:off + length]


def m_truncate(tok, q):
    ino, size = pi(q, "ino"), pi(q, "size", 0)
    i = get_inode(tok, ino)
    if not is_reg(i):
        return ENOENT, b""
    old = bytes(i["data"])
    new = old[:size] + b"\0" * max(0, size - len(old))
    with conn:
        conn.execute(
            "UPDATE inodes SET data=?, size=? WHERE token=? AND ino=?",
            (new, size, tok, ino),
        )
    return OK, b""


def m_link(tok, q):
    parent, name = pi(q, "parent"), p(q, "name")
    ino = pi(q, "ino", pi(q, "old_ino"))
    i = get_inode(tok, ino)
    if not is_reg(i):
        return EISDIR, b""
    if not is_dir(get_inode(tok, parent)):
        return ENOTDIR, b""
    if get_dentry(tok, parent, name):
        return EEXIST, b""
    with conn:
        conn.execute(
            "INSERT INTO dentries(token,parent,name,ino) VALUES (?,?,?,?)",
            (tok, parent, name, ino),
        )
        conn.execute(
            "UPDATE inodes SET nlink=nlink+1 WHERE token=? AND ino=?", (tok, ino)
        )
    return OK, struct.pack("<Q", ino)


def m_flush(tok, q):
    conn.commit()
    return OK, b""


def m_reset(tok, q):
    with conn:
        conn.execute("DELETE FROM dentries WHERE token=?", (tok,))
        conn.execute("DELETE FROM inodes WHERE token=?", (tok,))
        conn.execute("DELETE FROM meta WHERE token=?", (tok,))
    ensure_token(tok)
    return OK, b""


METHODS = {
    "list": m_list,
    "lookup": m_lookup,
    "create": m_create,
    "mkdir": m_mkdir,
    "unlink": m_unlink,
    "rmdir": m_rmdir,
    "write": m_write,
    "read": m_read,
    "truncate": m_truncate,
    "link": m_link,
    "flush": m_flush,
    "reset": m_reset,
}


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def send_bytes(self, body, ctype="application/octet-stream", code=200):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(body)

    def send_json(self, obj, code=200):
        self.send_bytes(json.dumps(obj).encode(), "application/json", code)

    def admin_ok(self, q):
        supplied = self.headers.get("X-Admin-Token") or p(q, "admin_token")
        if not ADMIN_TOKEN:
            self.send_json({"error": "set VTFS_ADMIN_TOKEN to use the console"}, 403)
            return False
        if supplied != ADMIN_TOKEN:
            self.send_json({"error": "invalid admin token"}, 403)
            return False
        return True

    def do_GET(self):
        global REQ_SEQ
        start = time.monotonic()
        u = urlparse(self.path)
        # latin-1: %XX -> exact byte (needed for binary/ASCII data).
        q = parse_qs(u.query, keep_blank_values=True, encoding="latin-1")

        # --- console API (/admin/api/*) ---
        if u.path == "/admin/api/logs":
            if self.admin_ok(q):
                since = int(p(q, "since", "0") or 0)
                self.send_json({
                    "next": LOG_SEQ,
                    "lines": [e for e in LOG_BUFFER if e["id"] > since],
                })
            return
        if u.path == "/admin/api/requests":
            if self.admin_ok(q):
                since = int(p(q, "since", "0") or 0)
                self.send_json({
                    "next": REQ_SEQ,
                    "rows": [e for e in REQ_BUFFER if e["id"] > since],
                })
            return

        method = "?"
        try:
            parts = u.path.split("/")
            method = parts[2] if len(parts) > 2 else ""
            tok = p(q, "token")
            if not tok or method not in METHODS:
                code, payload = EINVAL, b""
            else:
                with lock:
                    try:
                        code, payload = api_call(tok, method, q)
                    except Exception as exc:
                        try:
                            conn.rollback()
                        except Exception:
                            pass
                        code, payload = EINVAL, str(exc).encode("latin-1")[:256]
        except Exception as exc:
            code, payload = EINVAL, str(exc).encode("latin-1")[:256]

        self.send_bytes(struct.pack("<q", code) + payload)
        ms = round((time.monotonic() - start) * 1000, 1)
        REQ_SEQ += 1
        REQ_BUFFER.append({
            "id": REQ_SEQ, "time": timestamp(), "ip": self.client_address[0],
            "method": method, "path": u.path, "code": code,
            "bytes": len(payload), "ms": ms,
        })
        log_line(f"{method} {u.path} -> {code} ({len(payload)} B, {ms} ms)")

    def do_POST(self):
        u = urlparse(self.path)
        if u.path != "/admin/api/query":
            self.send_json({"error": "not found"}, 404)
            return
        q = parse_qs(u.query, keep_blank_values=True, encoding="latin-1")
        if not self.admin_ok(q):
            return
        length = int(self.headers.get("Content-Length", "0"))
        form = parse_qs(self.rfile.read(length).decode("utf-8", "replace"),
                        keep_blank_values=True)
        sql = form.get("sql", [""])[0].strip()
        if not sql:
            self.send_json({"error": "missing sql"}, 400)
            return

        clean = re.sub(r"^\s*(--[^\n]*\n\s*|/\*.*?\*/\s*)*", "", sql, flags=re.S).lstrip()
        if not clean.lower().startswith("select") and not ALLOW_WRITE_QUERIES:
            self.send_json({"error": "SELECT only; enable VTFS_ALLOW_WRITE_QUERIES=1 to write"}, 403)
            return
        try:
            with lock:
                cur = conn.conn.execute(sql)
                if cur.description:
                    cols = [d[0] for d in cur.description]
                    rows = []
                    for r in cur.fetchall():
                        vals = [r[c] for c in cols] if isinstance(r, dict) else list(r)
                        rows.append({c: jsonable(v) for c, v in zip(cols, vals)})
                    conn.commit()
                    self.send_json({"columns": cols, "rows": rows, "count": len(rows)})
                else:
                    conn.commit()
                    self.send_json({"ok": True, "rowcount": cur.rowcount})
            log_line(f"SQL: {sql[:120]}")
        except Exception as exc:
            self.send_json({"error": str(exc)}, 400)
            log_line(f"SQL ERROR: {exc}")

    def log_message(self, fmt, *args):
        pass


if __name__ == "__main__":
    if "--check" in sys.argv:
        try:
            conn.execute("SELECT 1").fetchone()
            conn.commit()
            print("Connection OK:",
                  "PostgreSQL/Supabase" if USING_POSTGRES
                  else f"local SQLite ({DB_PATH})")
            raise SystemExit(0)
        except SystemExit:
            raise
        except Exception as exc:
            print("Connection FAILED:", exc)
            raise SystemExit(1)

    log_line(f"VTFS server at http://{HOST}:{PORT}")
    log_line("Storage: " + ("PostgreSQL/Supabase" if USING_POSTGRES
                            else f"local SQLite ({DB_PATH})"))
    log_line("Admin API: " + ("/admin/api/* (VTFS_ADMIN_TOKEN)" if ADMIN_TOKEN
              else "DISABLED (set VTFS_ADMIN_TOKEN)"))
    ThreadingHTTPServer((HOST, PORT), Handler).serve_forever()
