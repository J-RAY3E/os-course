# Servidor de VTFS (parte 10) — PostgreSQL/Supabase

Servidor HTTP para el módulo `vtfs.ko`. Guarda nombres, metadatos **y contenido**
en PostgreSQL (Supabase) mediante `DATABASE_URL`. Si no hay `DATABASE_URL`,
usa SQLite local (`vtfs.db`) para poder probar sin credenciales.

```
proceso de usuario (ls, cat, echo, ln)
   → VFS → vtfs.ko → vtfs_http_call()  (kernel, http.c)
   → HTTP GET → ESTE SERVIDOR → psycopg3 → PostgreSQL/Supabase
```

## 1. Configurar Supabase

1. Crea un proyecto en https://supabase.com (plan free sirve).
2. En **SQL Editor** ejecuta [`supabase_schema.sql`](supabase_schema.sql).
3. En **Project Settings → Database → Connection string** copia la URI.
   Usa el *pooler* (puerto 6543) si tu red bloquea el 5432.
4. Exporta la variable (nunca la commitees; `.env.example` es plantilla):

```sh
export DATABASE_URL='postgresql://postgres.TU_REF:TU_PASS@aws-0-TU_REGION.pooler.supabase.com:6543/postgres'
python3 server.py          # escucha en 127.0.0.1:8080
```

Arranque sin Supabase (modo SQLite local, para desarrollo):

```sh
python3 server.py          # usa ./vtfs.db
VTFS_HOST=0.0.0.0 VTFS_PORT=8080 python3 server.py
```

El log dice `Storage: PostgreSQL/Supabase` o `Storage: SQLite local (...)`.

## 2. Probar con el `http.c` REAL

`test_http.c` **no reimplementa el protocolo**: hace `#include "../source/http.c"`
y llama directamente a `vtfs_http_call()` y `encode()`. Para que ese código de
kernel compile en user-space se usa `kernel_shim.h` (sustituye `sock_create_kern`,
`kmalloc`, `printk`, `kernel_recvmsg`, … por equivalentes POSIX) y
`shim/linux/inet.h`. `http.c` no se modifica.

```sh
gcc -I shim -O2 -Wall -o test_http test_http.c
./test_http                 # token "test-token"
./test_http mi-token        # otro espacio de nombres
```

20 comprobaciones: `encode()`, create/lookup/list, write+read, mkdir,
**hard link con contenido compartido**, unlink sin destruir el inode mientras
quede otro nombre, `rmdir` rechazado si no está vacío, `flush` y el camino de
error de transporte (`-2` = no hay servidor).

Dos cosas que el test real del `http.c` deja claras y el módulo debe respetar:

1. `fill_request()` **no codifica** parámetros: hay que pasar los valores ya
   codificados con `encode()` de `http.c` (si no, `"hello world"` rompe la
   petición HTTP y el servidor responde 400 → `vtfs_http_call` devuelve `-5`).
2. `parse_http_response()` copia el payload con `memcpy` y **no lo termina en
   `\0`** (el kernel no lo necesita); en user-space hay que limpiar el buffer
   antes de cada llamada.

Para probar con Python en lugar de C, puedes usar `curl` contra los
endpoints de la sección 3. La consola de administración (logs, peticiones y
SQL) está en la sección 6.

## 3. Contrato de red (idéntico a `http.c`)

Petición:
```
GET /api/<method>?token=<token>&<param>=<value>&... HTTP/1.1
```

Respuesta (siempre 200; el error real va en el int64):
```
HTTP/1.1 200 OK
Content-Length: N

[int64 little-endian: 0 = OK, >0 = error][payload de N-8 bytes]
```

Formato que espera el módulo (`vtfs_inode.c`, `vtfs_dir.c`, `vtfs_file.c`):
todos los enteros van como `u64` little-endian (`struct.pack("<Q")`).
`vtfs_http_call` ya separa el int64 de estado, así que el buffer del módulo
contiene **solo** el payload.

| método | parámetros | payload |
|---|---|---|
| `list` | `parent` | repetible `<Q ino><Q mode><Q len(name)>` + nombre |
| `lookup` | `parent`, `name` | `<Q ino><Q mode><Q size>` |
| `create` | `parent`, `name`, `mode` | `<Q ino>` nuevo |
| `mkdir` | `parent`, `name` | `<Q ino>` nuevo |
| `unlink` | `parent`, `name` | vacío |
| `rmdir` | `parent`, `name` | vacío |
| `write` | `ino`, `offset`, `len`, `data` | vacío; `data` acepta **hex** (módulo) o `%XX` (test) |
| `read` | `ino`, `offset`, `len` | bytes leídos |
| `truncate` | `ino`, `size` | vacío |
| `link` | `parent`, `name`, `old_ino` (o `ino`) | `<Q ino>` |
| `flush` | — | vacío (para `.fsync`) |
| `reset` | — | vacío (solo tests) |

Códigos: `1` EEXIST, `2` ENOENT, `3` EINVAL, `5` EISDIR, `6` ENOTDIR,
`7` ENOTEMPTY. Negativos = error de transporte en `http.c`.

## 4. Modelo de datos (hard links)

- `inodes(token, ino, mode, size, nlink, data BYTEA/BLOB)` — metadatos y bytes.
- `dentries(token, parent, name, ino)` — jerarquía de nombres.
- `meta(token, next_ino)` — contador; raíz = `1000`.

Un hard link son **dos filas en `dentries` con el mismo `ino`** y `nlink=2`;
no se copia el `data`. Al borrar un nombre se decrementa `nlink` y el blob se
elimina solo cuando llega a 0. Todo se filtra por `token`.

## 5. Para conectarlo al módulo del kernel

1. `../source/http.c`: cambiar `SERVER_IP`/`SERVER_PORT` a la IP real.
2. `../Makefile`: añadir `http.o` (`obj-m += source/vtfs.o` y
   `source-vtfs-objs := source/vtfs.o source/http.o`).
3. Guardar el token en `vtfs_fs_info` y pasarlo a cada `vtfs_http_call`.
4. Codificar nombres/valores con `encode()` (`http.c` no lo hace solo).
5. **No llamar `vtfs_http_call` con el mutex tomado**: abre socket y puede dormir.
6. Que el servidor asigne el `ino` (así no se repiten tras reiniciar).
7. Implementar `.fsync` como `flush`.

> Si la API oficial del curso usa otros nombres de parámetros, payloads
> binarios (`<QQQ>`) o códigos de error distintos, ajusta `METHODS`/`parse_qs`
> aquí y, si hace falta, el empaquetado del payload en `test_http.c`.

## 6. Consola de administración

El servidor expone una consola **protegida por token** (`VTFS_ADMIN_TOKEN`).
Sin esa variable las rutas `/admin/*` responden 403.

```sh
export VTFS_ADMIN_TOKEN='cambia-este-secreto'
VTFS_HOST=0.0.0.0 python3 server.py
```

- **Web:** http://<host>:8080/admin — pestañas *Logs*, *Peticiones* y
  *Consultas SQL*, con actualización automática cada 2 s. El token se guarda
  en `localStorage` del navegador.
- **CLI:** `python3 console.py` (usa `VTFS_ADMIN_TOKEN` y opcionalmente
  `VTFS_ADMIN_URL`). Comandos: `logs [n]`, `req [n]`, `sql <SELECT...>`,
  `help`, `exit`.
- **API cruda:**
  - `GET /admin/api/logs?since=<id>` → `{"next": id, "lines": [...]}`
  - `GET /admin/api/requests?since=<id>` → `{"next": id, "rows": [...]}`
  - `POST /admin/api/query` con `sql=<consulta>` → columnas/filas en JSON.

El token se manda en la cabecera `X-Admin-Token` (o `?admin_token=`).
Los logs y el historial de peticiones son **en memoria** (últimas 500,
se pierden al reiniciar); los datos de la FS están en la BD, no aquí.

Por defecto la consola SQL solo acepta `SELECT`. Para permitir escrituras:

```sh
export VTFS_ALLOW_WRITE_QUERIES=1     # cuidado: acceso total a la BD
```

Ejemplos:
```sql
SELECT token, ino, mode, size, nlink FROM inodes ORDER BY token, ino;
SELECT name, ino FROM dentries WHERE parent = 1000;
```

## 7. Despliegue en la nube

**Restricción clave:** `http.c` abre un socket TCP y envía HTTP **sin TLS**.
No puede hablar con un endpoint HTTPS. Por tanto el servidor debe exponer
**TCP plano en una IP:puerto**, no solo HTTPS. Eso descarta tal cual
Vercel, Cloud Run o Render/Railway (sus proxies terminan TLS).

Opciones viables, de más fácil a más robusta:

| Opción | Qué da | Ideal para |
|---|---|---|
| **VPS con IP pública** (Oracle Always Free, Hetzner, DigitalOcean, EC2, GCE) | IP:puerto plano, control total | **Recomendado** |
| **Fly.io** con `services.protocol = "tcp"` e IPv4 dedicada | contenedor con TCP plano | sin administrar VM |
| **Túnel TCP** (Cloudflare Tunnel `tcp://`, ngrok TCP de pago) | expone tu máquina local | demos rápidas |

Pasos con un VPS:

1. Crear la VM, instalar `python3` y `pip install 'psycopg[binary]'` (o
   `pip install -r requirements.txt` si lo creas).
2. Copiar esta carpeta; abrir el puerto 8080 en el firewall (idealmente
   solo desde la IP de tu máquina).
3. Exportar `DATABASE_URL` (Supabase), `VTFS_ADMIN_TOKEN` y
   `VTFS_HOST=0.0.0.0`; arrancar con `systemd`/`tmux`.
4. En `lab/vtfs/source/http.c`, cambiar `SERVER_IP` por la IP pública del
   VPS, recompilar con `make` y `sudo insmod source/vtfs.ko`.
5. Montar: `sudo mount -t vtfs "<token>" /mnt/vt`.

Con Supabase la BD ya está en la nube: el servidor solo guarda allí los
datos vía `DATABASE_URL`. Si el servidor también está en la nube, **todo**
el camino (`VFS → módulo → HTTP → servidor → Postgres`) queda remoto,
salvo el módulo del kernel que corre en tu máquina.

> Seguridad: no publiques `/admin` sin token, y no pongas la contraseña de
> Supabase en el repo. Usa los secretos del proveedor (Fly secrets, systemd
> `EnvironmentFile`, etc.).

## 8. Runbook: de cero a montar la FS

Todo verificado en este repo: `make` compila el módulo y `./test_http`
pasa 23/23 contra el servidor usando el `http.c` real.

### 1. Variables de entorno

```sh
cd lab/vtfs/server
cp .env.example .env       # SOLO la primera vez
```

Edita `.env` con tu editor. Mínimo para funcionar **sin** Supabase:

```ini
VTFS_HOST=127.0.0.1
VTFS_PORT=8080
VTFS_ADMIN_TOKEN=un-secreto-largo
# DATABASE_URL queda commented → usa SQLite local
```

Con Supabase (la BD en la nube) añade/descomenta:

```ini
DATABASE_URL=postgresql://postgres.TU_REF:TU_PASS@aws-0-TU_REGION.pooler.supabase.com:6543/postgres
VTFS_HOST=0.0.0.0          # si el servidor está en otra máquina
```

> `DATABASE_URL` lleva la **contraseña de la base de datos**, no la anon key.
> Antes, ejecuta `supabase_schema.sql` en el SQL Editor del proyecto.

### 2. Arrancar el servidor

```sh
cd lab/vtfs/server
./run.sh                   # carga .env y ejecuta server.py
```

En otra terminal comprueba:

```sh
curl -s -H 'X-Admin-Token: un-secreto-largo' \
  'http://127.0.0.1:8080/admin/api/logs?since=0'
```

### 3. Probar el cliente HTTP (sin kernel)

```sh
cd lab/vtfs/server
gcc -I shim -O2 -Wall -o test_http test_http.c
./test_http                # 23/23 OK
```

### 4. Compilar y cargar el módulo

```sh
cd lab/vtfs
make                       # genera source/vtfs.ko
sudo insmod source/vtfs.ko
dmesg | tail -5            # debe decir "VTFS joined the kernel"
```

Si el servidor no está en esta máquina, edita antes `source/http.c`:

```c
const char *SERVER_IP = "IP_DEL_SERVIDOR";
const int SERVER_PORT = 8080;
```

y vuelve a `make`.

### 5. Montar y usar

```sh
sudo mkdir -p /mnt/vt
sudo mount -t vtfs "vtfs-token" /mnt/vt   # el token está hardcodeado en vtfs_main.c
cd /mnt/vt
touch hola.txt
echo "hello world" > hola.txt
cat hola.txt
mkdir carpeta
ln hola.txt copia.txt
ls -l
cat copia.txt
```

El token `"vtfs-token"` viene de `source/vtfs_main.c` (`info->token =
kstrdup("vtfs-token", ...)`). El servidor acepta cualquier token y separa
los datos por token.

### 6. Verificación desde la consola

- Web: http://127.0.0.1:8080/admin (pon el token admin en el campo).
- CLI: `VTFS_ADMIN_TOKEN=un-secreto-largo python3 console.py`
  ```
  vtfs> req 20
  vtfs> sql SELECT token, ino, mode, size, nlink FROM inodes;
  vtfs> sql SELECT parent, name, ino FROM dentries;
  ```
- `dmesg -w` en otra terminal muestra los logs del módulo.

### 7. Limpieza

```sh
cd / && sudo umount /mnt/vt
sudo rmmod vtfs
```

Los archivos sobreviven: están en `vtfs.db` o en Supabase, no en la RAM
del kernel. Vuelve a montar con el mismo token y seguirán ahí.
