#include "vtfs.h"

static int vtfs_iterate_shared(struct file* file, struct dir_context* ctx) {
  struct inode* dir = file_inode(file);
  struct vtfs_fs_info* info = VTFS_SB(dir->i_sb);
  struct vtfs_name* name;
  struct vtfs_object* obj;
  unsigned long n = 2;
  bool found = false;

  if (!dir_emit_dots(file, ctx))
    return 0;

  mutex_lock(&info->lock);
  list_for_each_entry(name, &info->names, list) {
    found = false;
    if (name->parent != dir->i_ino)
      continue;

    if (n < ctx->pos) {
      n++;
      continue;
    }

    ctx->pos = n;

    list_for_each_entry(obj, &info->objects, list) {
      if (obj->ino == name->target) {
        found = true;
        break;
      }
    }

    if (!found) {
      continue;
    }

    if (!dir_emit(
            ctx, name->name, strlen(name->name), name->target, S_ISDIR(obj->mode) ? DT_DIR : DT_REG
        )) {
      mutex_unlock(&info->lock);
      return 0;
    }
    n++;
  }

  ctx->pos = n;
  mutex_unlock(&info->lock);
  return 0;
}

const struct file_operations vtfs_dir_ops = {.iterate_shared = vtfs_iterate_shared};
