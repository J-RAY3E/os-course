#!/usr/bin/env python3
"""Minimal VTFS server (part 10) - stores filesystem data in SQL.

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
"""

import os
import struct
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

SERVER_DIR = os.path.dirname(os.path.abspath(__file__))
if SERVER_DIR not in sys.path:
    sys.path.insert(0, SERVER_DIR)

from utils import db
from utils.config import (  # noqa: E402,F401
    DB_PATH,
    EEXIST,
    EINVAL,
    EISDIR,
    ENOENT,
    ENOTDIR,
    ENOTEMPTY,
    HOST,
    MODE_DIR,
    MODE_REG,
    OK,
    PORT,
    ROOT_INO,
    USING_POSTGRES,
)
from utils.db import conn  # noqa: E402,F401
from utils.fs import METHODS, api_call  # noqa: E402


def log_line(text):
    print(f"[{time.strftime('%H:%M:%S')}] {text}", flush=True)


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def send_bytes(self, body, ctype="application/octet-stream", code=200):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        start = time.monotonic()
        u = urlparse(self.path)
        # latin-1: %XX -> exact byte (needed for binary/ASCII data).
        q = parse_qs(u.query, keep_blank_values=True, encoding="latin-1")

        method = "?"
        try:
            parts = u.path.split("/")
            method = parts[2] if len(parts) > 2 else ""
            tok = q.get("token", [""])[0]
            if not tok or method not in METHODS:
                code, payload = EINVAL, b""
            else:
                with db.lock:
                    try:
                        code, payload = api_call(tok, method, q)
                    except Exception as exc:
                        try:
                            db.rollback()
                        except Exception:
                            pass
                        code, payload = EINVAL, str(exc).encode("latin-1")[:256]
        except Exception as exc:
            code, payload = EINVAL, str(exc).encode("latin-1")[:256]

        self.send_bytes(struct.pack("<q", code) + payload)
        ms = round((time.monotonic() - start) * 1000, 1)
        log_line(f"{method} {u.path} -> {code} ({len(payload)} B, {ms} ms)")

    def log_message(self, fmt, *args):
        pass


if __name__ == "__main__":
    if "--check" in sys.argv:
        try:
            db.execute("SELECT 1").fetchone()
            db.commit()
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
    ThreadingHTTPServer((HOST, PORT), Handler).serve_forever()
