#include "http.h"
#include "vtfs.h"

/*
 * list devuelve, después de los 8 bytes del int64 de estado, registros:
 *   <Q ino><Q mode><Q name_len> + name_len bytes del nombre
 * El buffer se limpia antes de la llamada: un registro todo ceros marca
 * el final, porque vtfs_http_call() no devuelve la longitud del payload.
 */
static int vtfs_iterate_shared(struct file* file, struct dir_context* ctx) {
  struct inode* dir = file_inode(file);
  struct vtfs_fs_info* info = VTFS_SB(dir->i_sb);
  const size_t cap = 4096;
  size_t pos = 0; /* vtfs_http_call devuelve el código aparte; resp es el payload */
  char* buf;
  char parent[32];
  int64_t code;
  unsigned long n = 2;
  int ret = 0;

  if (!dir_emit_dots(file, ctx))
    return 0;

  buf = kzalloc(cap, GFP_KERNEL);
  if (!buf)
    return -ENOMEM;

  snprintf(parent, sizeof(parent), "%lu", (unsigned long)dir->i_ino);
  code = vtfs_http_call(info->token, "list", buf, cap, 2, "parent", parent);
  if (code != 0) {
    kfree(buf);
    return -EIO;
  }

  while (pos + 3 * sizeof(u64) <= cap) {
    u64 ino, mode, name_len;
    memcpy(&ino, buf + pos, sizeof(ino));
    memcpy(&mode, buf + pos + sizeof(u64), sizeof(mode));
    memcpy(&name_len, buf + pos + 2 * sizeof(u64), sizeof(name_len));
    pos += 3 * sizeof(u64);

    if (ino == 0 && mode == 0 && name_len == 0)
      break; /* registro centinela */
    if (name_len == 0 || name_len > cap - pos) {
      ret = -EIO;
      break;
    }

    if (n >= ctx->pos &&
        !dir_emit(ctx, buf + pos, name_len, ino,
                  S_ISDIR(mode) ? DT_DIR : DT_REG)) {
      break;
    }
    pos += name_len;
    n++;
  }

  kfree(buf);
  return ret;
}

const struct file_operations vtfs_dir_ops = {
    .iterate_shared = vtfs_iterate_shared,
};
