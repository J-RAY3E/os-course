#!/usr/bin/env python3
"""Consola CLI para administrar el servidor VTFS.

    export VTFS_ADMIN_TOKEN='secreto'      # el mismo del servidor
    python3 console.py                     # o VTFS_ADMIN_URL=http://host:8080

Comandos: logs [n] · req [n] · sql <SELECT ...> · help · exit
"""
import json
import os
import urllib.error
import urllib.parse
import urllib.request

BASE = os.environ.get("VTFS_ADMIN_URL", "http://127.0.0.1:8080")
TOKEN = os.environ.get("VTFS_ADMIN_TOKEN", "")
HEADERS = {"X-Admin-Token": TOKEN}


def http_json(path, params=None, data=None):
    url = BASE + path
    if params:
        url += "?" + urllib.parse.urlencode(params)
    body = urllib.parse.urlencode(data).encode() if data else None
    req = urllib.request.Request(url, data=body, headers=HEADERS)
    try:
        with urllib.request.urlopen(req, timeout=10) as r:
            return json.load(r)
    except urllib.error.HTTPError as e:
        return {"error": e.read().decode()[:300]}


def show_logs(n):
    out = http_json("/admin/api/logs", {"since": 0})
    for item in out.get("lines", [])[-n:]:
        print(item["text"])


def show_requests(n):
    out = http_json("/admin/api/requests", {"since": 0})
    rows = out.get("rows", [])[-n:]
    print(f"{'#':>4}  {'hora':>8}  {'ip':<15} {'method':<6} {'path':<24} "
          f"{'code':>4} {'bytes':>6} {'ms':>7}")
    for r in rows:
        print(f"{r['id']:>4}  {r['time']:>8}  {r['ip']:<15} {r['method']:<6} "
              f"{r['path']:<24} {r['code']:>4} {r['bytes']:>6} {r['ms']:>7}")


def show_sql(sql):
    out = http_json("/admin/api/query", data={"sql": sql})
    if out.get("error"):
        print("ERROR:", out["error"])
        return
    if "columns" not in out:
        print(f"OK · {out.get('rowcount')} filas afectadas")
        return
    cols = out["columns"]
    rows = [[json.dumps(r.get(c)) for c in cols] for r in out["rows"]]
    widths = [max(len(c), *(len(r[i]) for r in rows)) if rows else len(c)
              for i, c in enumerate(cols)]
    print("  ".join(c.ljust(widths[i]) for i, c in enumerate(cols)))
    print("  ".join("-" * w for w in widths))
    for r in rows:
        print("  ".join(v.ljust(widths[i]) for i, v in enumerate(r)))
    print(f"({out['count']} filas)")


HELP = """Comandos:
  logs [n]          últimas n líneas de log (default 20)
  req [n]           últimas n peticiones (default 20)
  sql <consulta>    ejecuta la consulta (SELECT por defecto)
  help              esta ayuda
  exit              salir

Ejemplos:
  sql SELECT token, ino, mode, size, nlink FROM inodes ORDER BY ino;
  sql SELECT name, ino FROM dentries WHERE parent = 1000;
"""

print("VTFS console ·", BASE, "· token:", "sí" if TOKEN else "NO (define VTFS_ADMIN_TOKEN)")
print("Escribe 'help' para ver los comandos.")
while True:
    try:
        line = input("vtfs> ").strip()
    except (EOFError, KeyboardInterrupt):
        print()
        break
    if not line:
        continue
    if line in ("exit", "quit"):
        break
    if line == "help":
        print(HELP, end="")
    elif line == "logs" or line.startswith("logs "):
        show_logs(int(line.split()[1]) if len(line.split()) > 1 else 20)
    elif line == "req" or line.startswith("req "):
        show_requests(int(line.split()[1]) if len(line.split()) > 1 else 20)
    elif line.startswith("sql "):
        show_sql(line[4:])
    else:
        print("comando desconocido; escribe 'help'")
