"""SQLite/PostgreSQL connection, schema bootstrap and reconnection."""

import sqlite3
import sys
import threading

from .config import DATABASE_URL, DB_PATH, USING_POSTGRES


class _Connection:
    def __init__(self, conn, postgres):
        self.conn = conn
        self.postgres = postgres

    def execute(self, sql, params=()):
        if self.postgres:
            sql = sql.replace("?", "%s")
        return self.conn.execute(sql, params)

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


def _pg_connect():
    return psycopg.connect(
        DATABASE_URL,
        row_factory=dict_row,
        prepare_threshold=None,
        connect_timeout=15,
        application_name="vtfs",
    )


if USING_POSTGRES:
    try:
        import psycopg
        from psycopg.rows import dict_row
    except ImportError as exc:
        sys.stderr.write(
            "ERROR: PostgreSQL support needs psycopg.\n"
            "  pip install 'psycopg[binary]'\n"
        )
        raise SystemExit(1) from exc

    print("Storage: PostgreSQL/Supabase", flush=True)
    try:
        conn = _Connection(_pg_connect(), True)
    except Exception as exc:
        sys.stderr.write(
            "ERROR: could not connect to PostgreSQL/Supabase.\n"
            f"  {type(exc).__name__}: {exc}\n\n"
            "Check DATABASE_URL in .env. Copy it verbatim from:\n"
            "  Supabase -> Project Settings -> Database -> Connection string\n"
            "and replace [YOUR-PASSWORD]. If the password contains special\n"
            "characters (@ : / # ? & %), it must be percent-encoded.\n"
        )
        raise SystemExit(1) from exc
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


def setup(connection=None):
    target = connection or conn
    if USING_POSTGRES:
        with target:
            for stmt in DDL:
                target.execute(stmt)
    else:
        target.conn.executescript(";\n".join(DDL))


def execute(sql, params=()):
    return conn.execute(sql, params)


def commit():
    conn.commit()


def rollback():
    conn.rollback()


def reconnect_postgres():
    global conn
    old = conn
    try:
        old.conn.close()
    except Exception:
        pass
    conn = _Connection(_pg_connect(), True)
    setup(conn)
    print("PostgreSQL/Supabase: connection re-established", flush=True)


def is_connection_lost(exc):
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


setup()
