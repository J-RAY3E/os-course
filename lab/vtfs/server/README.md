# VTFS server

HTTP server for the VTFS kernel module. It stores file contents and metadata in
SQL: **SQLite** by default, or **PostgreSQL/Supabase** when `DATABASE_URL` is set.

The module talks to this server with plain HTTP:

```
GET /api/<method>?token=<token>&<param>=<value>&...
```

The response is always HTTP 200 with a binary body:

```
<int64 little-endian status><payload>
```

`0` means success. Positive values are filesystem errors (`1` EEXIST, `2` ENOENT,
`3` EINVAL, `5` EISDIR, `6` ENOTDIR, `7` ENOTEMPTY). Negative values are transport
errors (`-2` connection refused, `-5` bad HTTP status, `-7` short response).

## Requirements

- Python 3.10 or newer.
- `psycopg` only if you use PostgreSQL/Supabase:

```sh
pip install 'psycopg[binary]'
```

SQLite support is built into Python.

## Quick start (local SQLite)

```sh
cd lab/vtfs/server
cp .env.example .env      # optional; leave DATABASE_URL empty
python3 server.py
```

The server listens on `http://127.0.0.1:8080` and creates `vtfs.db` in the
`server/` directory. Tables are created automatically on first start.

To check the database connection without starting the server:

```sh
python3 server.py --check
```

Expected output:

```
Storage: local SQLite (/path/to/server/vtfs.db)
Connection OK: local SQLite (/path/to/server/vtfs.db)
```

## Using Supabase (PostgreSQL)

1. Create a project at <https://supabase.com>.
2. Open **Project Settings → Database → Connection string → URI**.
3. Choose the **transaction pooler** (port **6543**) if your network blocks
   port 5432. This server disables prepared statements automatically, which is
   required for that pooler.
4. Copy the URI **verbatim** and replace only `[YOUR-PASSWORD]` with the
   database password. The **anon key** and **service_role key** do not work
   here: this is a direct PostgreSQL connection.
5. If the password contains special characters (`@ : / # ? & %`), percent-encode
   it inside the URI. Example: `p@ss` becomes `p%40ss`.
6. Put the URI in `lab/vtfs/server/.env`:

```sh
DATABASE_URL=postgresql://postgres.TU_REF:TU_PASSWORD@aws-0-TU_REGION.pooler.supabase.com:6543/postgres?sslmode=require
```

7. Install the driver and test the connection:

```sh
pip install 'psycopg[binary]'
python3 server.py --check
```

Expected output:

```
Storage: PostgreSQL/Supabase
Connection OK: PostgreSQL/Supabase
```

8. Start the server:

```sh
python3 server.py
```

The schema is also created automatically. `supabase_schema.sql` is only needed
if you prefer to create the tables manually from the Supabase SQL editor:

```sh
psql "$DATABASE_URL" -f supabase_schema.sql
```

`.env` is listed in `.gitignore`. **Never commit it.**

## Configuration

| Variable | Default | Purpose |
|---|---|---|
| `DATABASE_URL` | empty | PostgreSQL/Supabase URI. Empty means SQLite. |
| `VTFS_DB_PATH` | `server/vtfs.db` | SQLite file path. |
| `VTFS_HOST` | `127.0.0.1` | Listening address. |
| `VTFS_PORT` | `8080` | Listening port. |

The kernel module still has `SERVER_IP` and `SERVER_PORT` compiled in
(`127.0.0.1:8080`). Change them in `source/http.c` if the server runs elsewhere.

## API methods

| Method | Parameters | Purpose |
|---|---|---|
| `list` | `parent` | List a directory. |
| `lookup` | `parent`, `name` | Resolve a name. |
| `create` | `parent`, `name`, `mode` | Create a regular file. |
| `mkdir` | `parent`, `name` | Create a directory. |
| `unlink` | `parent`, `name` | Remove a file name. |
| `rmdir` | `parent`, `name` | Remove an empty directory. |
| `read` | `ino`, `offset`, `len` | Read file bytes. |
| `write` | `ino`, `offset`, `len`, `data` | Write file bytes (hex or `%XX`). |
| `link` | `parent`, `name`, `old_ino` | Create a hard link. |
| `flush` | none | Commit the transaction. |

`token` is required on every request. It is a namespace, not a password: every
client using the same token sees the same files.

## Tests

From `lab/vtfs`:

```sh
python3 -m unittest discover -s test -p 'test_server.py' -v
```

The tests use a temporary SQLite database and do not need Supabase.

## Layout

```
server.py          HTTP entry point and request handler
utils/config.py    .env loading and protocol constants
utils/db.py        SQLite/PostgreSQL connection, schema and reconnection
utils/fs.py        filesystem operations and API dispatch
```

## Security notes

- The token only separates namespaces; there is no authentication or TLS.
- Keep `VTFS_HOST=127.0.0.1` for local demos. Do not expose this server to the
  internet as-is.
- The HTTP client in the kernel uses one connection per operation and a request
  buffer of about 2 KB, so large writes must be split into smaller chunks.
