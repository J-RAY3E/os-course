/*
 * test_http.c — prueba que usa el http.c REAL del módulo.
 *
 * En lugar de reimplementar el protocolo, este archivo hace:
 *     #include "kernel_shim.h"
 *     #include "../source/http.c"
 * y llama a vtfs_http_call() / encode() directamente. El shim solo traduce
 * las primitivas del kernel a POSIX; la lógica bajo prueba es la original.
 *
 *   gcc -I shim -O2 -Wall -o test_http test_http.c
 *   python3 server.py &          # en otra terminal
 *   ./test_http [token]
 */
#include "kernel_shim.h"
#include "../source/http.c"

/* prefijo V_ para no chocar con los macros ENOENT/EEXIST de errno.h */
enum { V_OK = 0, V_EEXIST = 1, V_ENOENT = 2, V_EINVAL = 3, V_EISDIR = 5,
       V_ENOTDIR = 6, V_ENOTEMPTY = 7 };

static int failures = 0;

static void check(const char *name, int64_t got, int64_t want) {
  printf("  %-42s %s", name, got == want ? "OK" : "FAIL");
  if (got != want) printf(" (got %lld, want %lld)", (long long)got, (long long)want);
  putchar('\n');
  if (got != want) failures++;
}

#define CALL(want, method, nargs, ...)                                        \
  do {                                                                       \
    /* parse_http_response() no termina el payload con '\0': limpiamos antes */ \
    memset(buf, 0, sizeof(buf));                                             \
    int64_t rc_ = vtfs_http_call(token, method, buf, sizeof(buf),             \
                                 nargs, __VA_ARGS__);                        \
    check(method, rc_, want);                                                \
  } while (0)

int main(int argc, char **argv) {
  const char *token = argc > 1 ? argv[1] : "test-token";
  char buf[4096];
  char enc[64];

  /* http.c trae SERVER_IP = "0.0.0.0"; apuntamos al servidor de la prueba.
     SERVER_PORT ya es 8080. SERVER_IP es puntero a const char, se reasigna. */
  SERVER_IP = "127.0.0.1";

  printf("== Probando ../source/http.c real (vtfs_http_call) ==\n");

  /* encode() también viene de http.c */
  encode("a b", enc); /* firma real: encode(src, dst) */
  check("encode() de http.c", strcmp(enc, "a%20b") == 0 ? V_OK : -1, V_OK);

  check("reset", vtfs_http_call(token, "reset", buf, sizeof(buf), 0), V_OK);

  CALL(V_ENOENT, "lookup", 2, "parent", "1000", "name", "a.txt");
  CALL(V_OK, "create", 3, "parent", "1000", "name", "a.txt", "mode", "33279");
  char ino[32];
  snprintf(ino, sizeof(ino), "%ld", strtol(buf, NULL, 10));
  printf("  -> a.txt recibió ino %s\n", ino);

  /* http.c NO codifica los parámetros: hay que pasarlos ya codificados
     con el encode() real de http.c, igual que hará el módulo del kernel. */
  char data_enc[64];
  encode("hello world", data_enc);
  CALL(V_OK, "write", 4, "ino", ino, "offset", "0", "len", "11", "data", data_enc);
  CALL(V_OK, "read", 3, "ino", ino, "offset", "0", "len", "11");
  check("payload del read", strcmp(buf, "hello world") == 0 ? V_OK : -1, V_OK);

  CALL(V_OK, "mkdir", 3, "parent", "1000", "name", "dir", "mode", "16895");
  char dir[32];
  snprintf(dir, sizeof(dir), "%ld", strtol(buf, NULL, 10));
  CALL(V_OK, "create", 3, "parent", dir, "name", "b.txt", "mode", "33279");
  CALL(V_OK, "list", 1, "parent", dir);
  check("list contiene b.txt", strstr(buf, "b.txt") ? V_OK : V_ENOENT, V_OK);

  CALL(V_OK, "link", 3, "parent", "1000", "name", "hard.txt", "ino", ino);
  CALL(V_OK, "lookup", 2, "parent", "1000", "name", "hard.txt");
  check("hard link -> mismo ino", strncmp(buf, ino, strlen(ino)) == 0 ? V_OK : -1, V_OK);

  CALL(V_OK, "unlink", 2, "parent", "1000", "name", "a.txt");
  CALL(V_OK, "read", 3, "ino", ino, "offset", "0", "len", "11");
  check("contenido compartido", strcmp(buf, "hello world") == 0 ? V_OK : -1, V_OK);
  CALL(V_OK, "unlink", 2, "parent", "1000", "name", "hard.txt");
  CALL(V_ENOENT, "lookup", 2, "parent", "1000", "name", "hard.txt");

  CALL(V_ENOTEMPTY, "rmdir", 2, "parent", "1000", "name", "dir");
  CALL(V_OK, "unlink", 2, "parent", dir, "name", "b.txt");
  CALL(V_OK, "rmdir", 2, "parent", "1000", "name", "dir");

  check("flush", vtfs_http_call(token, "flush", buf, sizeof(buf), 0), V_OK);

  /* Camino de error de transporte del propio http.c: -2 = fallo connect */
  SERVER_IP = "127.0.0.2"; /* loopback sin servidor en el puerto 8080 */
  check("sin servidor -> -2", vtfs_http_call(token, "list", buf, sizeof(buf),
                                             1, "parent", "1000"), -2);

  printf("\n%s  (%d fallos)\n", failures ? "FALLÓ" : "TODO OK", failures);
  return failures ? 1 : 0;
}
