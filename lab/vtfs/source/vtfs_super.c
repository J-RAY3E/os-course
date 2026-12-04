#include "vtfs.h"

// create inode
struct inode* vtfs_get_inode(
    struct super_block* sb, const struct inode* dir, umode_t mode, int i_ino
) {
  struct inode* inode = new_inode(sb);

  if (inode != NULL) {
    inode_init_owner(&nop_mnt_idmap, inode, dir, mode);
  }

  inode->i_ino = i_ino;
  inode->i_mode = mode;
  inode->i_op = &vtfs_inode_ops;
  if (S_ISDIR(mode))
    inode->i_fop = &vtfs_dir_ops;

  else if (S_ISREG(mode))
    inode->i_fop = &vtfs_file_ops;

  return inode;
};

struct vtfs_object* vtfs_seed_object(
    struct super_block* sb,
    ino_t ino,
    ino_t parent,
    char* name,
    umode_t mode,
    char* data,
    size_t size
) {
  struct vtfs_fs_info* info = VTFS_SB(sb);
  struct vtfs_name* nm = kzalloc(sizeof(*name), GFP_KERNEL);
  struct vtfs_object* obj = kzalloc(sizeof(*obj), GFP_KERNEL);

  if (!obj || !name)
    return NULL;

  strscpy(nm->name, name, sizeof(nm->name));
  obj->ino = ino;
  nm->target = ino;
  nm->parent = parent;
  obj->mode = mode;

  if (data) {
    obj->data = kmemdup(data, size, GFP_KERNEL);
    if (!obj->data) {
      kfree(obj);
      kfree(nm);
      return NULL;
    }
    obj->size = size;
  }

  list_add_tail(&obj->list, &info->objects);
  list_add_tail(&nm->list, &info->names);

  return obj;
}

static void vtfs_put_super(struct super_block* sb) {
  struct vtfs_fs_info* info = VTFS_SB(sb);
  struct vtfs_object* obj;
  struct vtfs_object* tmp;

  struct vtfs_name* name;
  struct vtfs_name* name_tmp;

  mutex_lock(&info->lock);

  list_for_each_entry_safe(name, name_tmp, &info->names, list) {
    list_del(&name->list);
    kfree(name);
  }

  list_for_each_entry_safe(obj, tmp, &info->objects, list) {
    list_del(&obj->list);

    kfree(obj->data);
    kfree(obj);
  }

  mutex_unlock(&info->lock);
  mutex_destroy(&info->lock);

  kfree(info);
  sb->s_fs_info = NULL;
}

static void vtfs_evict_inode(struct inode* inode) {
  struct vtfs_fs_info* info = VTFS_SB(inode->i_sb);
  struct vtfs_object *obj, *tmp;

  clear_inode(inode);

  mutex_lock(&info->lock);
  list_for_each_entry_safe(obj, tmp, &info->objects, list) {
    if (obj->ino == inode->i_ino) {
      list_del(&obj->list);
      mutex_unlock(&info->lock);
      kfree(obj->data);
      kfree(obj);
      return;
    }
  }
  mutex_unlock(&info->lock);
}

const struct super_operations vtfs_super_ops = {
    .put_super = vtfs_put_super,
    .evict_inode = vtfs_evict_inode,
};
