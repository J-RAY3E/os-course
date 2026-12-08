"""Filesystem operations exposed through the HTTP API."""

import struct

from . import db
from .config import (
    EEXIST,
    EISDIR,
    ENOENT,
    ENOTDIR,
    ENOTEMPTY,
    MODE_DIR,
    MODE_REG,
    OK,
    ROOT_INO,
    S_IFDIR,
    S_IFREG,
    USING_POSTGRES,
)


def p(q, name, default=""):
    return q.get(name, [default])[0]


def pi(q, name, default=None):
    try:
        return int(p(q, name))
    except (ValueError, TypeError):
        return default


def decode_data(text, length):
    """Accept both formats used by the module: hex (bin2hex) and %XX."""
    if len(text) == 2 * length and all(
        c in "0123456789abcdefABCDEF" for c in text
    ):
        return bytes.fromhex(text)
    return text.encode("latin-1")[:length]


def ensure_token(tok):
    if db.execute("SELECT 1 FROM meta WHERE token=?", (tok,)).fetchone() is None:
        with db.conn:
            db.execute("INSERT INTO meta VALUES (?, ?)", (tok, 101))
            db.execute(
                "INSERT INTO inodes(token,ino,mode,size,nlink,data) "
                "VALUES (?,?,?,0,1,?)",
                (tok, ROOT_INO, MODE_DIR, b""),
            )


def get_inode(tok, ino):
    return db.execute(
        "SELECT * FROM inodes WHERE token=? AND ino=?", (tok, ino)
    ).fetchone()


def get_dentry(tok, parent, name):
    return db.execute(
        "SELECT * FROM dentries WHERE token=? AND parent=? AND name=?",
        (tok, parent, name),
    ).fetchone()


def alloc_ino(tok):
    row = db.execute(
        "SELECT next_ino FROM meta WHERE token=?", (tok,)
    ).fetchone()
    ino = row["next_ino"]
    db.execute("UPDATE meta SET next_ino=? WHERE token=?", (ino + 1, tok))
    return ino


def is_dir(inode):
    return inode is not None and (inode["mode"] & 0o170000) == S_IFDIR


def is_reg(inode):
    return inode is not None and (inode["mode"] & 0o170000) == S_IFREG


def m_list(tok, q):
    parent = pi(q, "parent")
    if not is_dir(get_inode(tok, parent)):
        return ENOTDIR, b""
    rows = db.execute(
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
    with db.conn:
        db.execute(
            "INSERT INTO inodes(token,ino,mode,size,nlink,data) "
            "VALUES (?,?,?,0,1,?)",
            (tok, ino, mode, b""),
        )
        db.execute(
            "INSERT INTO dentries(token,parent,name,ino) VALUES (?,?,?,?)",
            (tok, parent, name, ino),
        )
    return OK, struct.pack("<Q", ino)


def m_mkdir(tok, q):
    code, payload = m_create(tok, q)
    if code == OK:
        ino = struct.unpack("<Q", payload)[0]
        with db.conn:
            db.execute(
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
    with db.conn:
        db.execute(
            "DELETE FROM dentries WHERE token=? AND parent=? AND name=?",
            (tok, parent, name),
        )
        if i["nlink"] <= 1:
            db.execute(
                "DELETE FROM inodes WHERE token=? AND ino=?", (tok, d["ino"])
            )
        else:
            db.execute(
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
    if db.execute(
        "SELECT 1 FROM dentries WHERE token=? AND parent=? LIMIT 1",
        (tok, d["ino"]),
    ).fetchone():
        return ENOTEMPTY, b""
    with db.conn:
        db.execute(
            "DELETE FROM dentries WHERE token=? AND parent=? AND name=?",
            (tok, parent, name),
        )
        db.execute("DELETE FROM inodes WHERE token=? AND ino=?", (tok, d["ino"]))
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
    with db.conn:
        db.execute(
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
    with db.conn:
        db.execute(
            "INSERT INTO dentries(token,parent,name,ino) VALUES (?,?,?,?)",
            (tok, parent, name, ino),
        )
        db.execute(
            "UPDATE inodes SET nlink=nlink+1 WHERE token=? AND ino=?", (tok, ino)
        )
    return OK, struct.pack("<Q", ino)


def m_flush(tok, q):
    db.commit()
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
    "link": m_link,
    "flush": m_flush,
}


def _run_api(tok, method, q):
    if USING_POSTGRES and (db.conn.conn.closed or db.conn.conn.broken):
        db.reconnect_postgres()
    ensure_token(tok)
    code, payload = METHODS[method](tok, q)
    db.commit()
    return code, payload


def api_call(tok, method, q):
    try:
        return _run_api(tok, method, q)
    except Exception as exc:
        try:
            db.rollback()
        except Exception:
            pass
        if not db.is_connection_lost(exc):
            raise
        db.reconnect_postgres()
        return _run_api(tok, method, q)
