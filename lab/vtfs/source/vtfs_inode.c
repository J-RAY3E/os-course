#include "vtfs.h"

// inode operations
static struct dentry* vtfs_lookup(
    struct inode* parent_inode, struct dentry* child_dentry, unsigned int flag
) {
  // dos cosas inode del directorio  y  dentry  del objeto que se esta buscando dir/file
  struct vtfs_fs_info* info = VTFS_SB(parent_inode->i_sb);
  struct vtfs_name* name = NULL;
  struct vtfs_object* obj = NULL;
  struct inode* new_inode = NULL;
  bool found = false;

  mutex_lock(&info->lock);
  list_for_each_entry(name, &info->names, list) {
    if (parent_inode->i_ino == name->parent && !strcmp(name->name, child_dentry->d_name.name)) {
      found = true;
      break;
    }
  }

  if (!found) {
    mutex_unlock(&info->lock);
    return NULL;
  }

  list_for_each_entry(obj, &info->objects, list) {
    if (name->target == obj->ino) {
      new_inode = vtfs_get_inode(parent_inode->i_sb, NULL, obj->mode, obj->ino);
      if (new_inode)
        new_inode->i_size = obj->size;

      break;
    }
  }

  mutex_unlock(&info->lock);

  if (new_inode)
    d_add(child_dentry, new_inode);

  return NULL;
}

static int vtfs_create(
    struct mnt_idmap* idmap,
    struct inode* parent_inode,
    struct dentry* child_dentry,
    umode_t mode,
    bool excl
) {
  struct vtfs_fs_info* info = VTFS_SB(parent_inode->i_sb);
  struct vtfs_object* obj;
  struct vtfs_name* name;
  struct inode* new_inode;

  (void)idmap;
  (void)excl;

  name = kzalloc(sizeof(*name), GFP_KERNEL);
  obj = kzalloc(sizeof(*obj), GFP_KERNEL);

  if (!obj || !name)
    return -ENOMEM;

  strscpy(name->name, child_dentry->d_name.name, sizeof(name->name));
  name->parent = parent_inode->i_ino;
  obj->mode = mode | S_IFREG;

  mutex_lock(&info->lock);

  name->target = info->next_ino;
  obj->ino = info->next_ino++;

  new_inode = vtfs_get_inode(parent_inode->i_sb, NULL, obj->mode, obj->ino);

  if (!new_inode) {
    mutex_unlock(&info->lock);
    return -ENOMEM;
  }

  list_add_tail(&name->list, &info->names);
  list_add_tail(&obj->list, &info->objects);

  new_inode->i_size = 0;

  mutex_unlock(&info->lock);

  d_add(child_dentry, new_inode);

  return 0;
}

static int vtfs_link(struct dentry* old_dentry, struct inode* dir, struct dentry* new_dentry) {
  struct vtfs_fs_info* info = VTFS_SB(dir->i_sb);
  struct inode* rl_inode = d_inode(old_dentry);
  struct vtfs_name* name;
  if (S_ISDIR(rl_inode->i_mode))
    return -EPERM;
  if (dir->i_sb != old_dentry->d_sb)
    return -EXDEV;
  if (d_inode(new_dentry))
    return -EEXIST;

  name = kzalloc(sizeof(*name), GFP_KERNEL);
  if (!name)
    return -ENOMEM;

  strscpy(name->name, new_dentry->d_name.name, sizeof(name->name));
  name->target = rl_inode->i_ino;
  name->parent = dir->i_ino;

  mutex_lock(&info->lock);
  list_add_tail(&name->list, &info->names);
  inc_nlink(rl_inode);
  mutex_unlock(&info->lock);

  d_add(new_dentry, rl_inode);

  return 0;
}

static int vtfs_unlink(struct inode* parent_inode, struct dentry* child_dentry) {
  struct vtfs_fs_info* info = VTFS_SB(parent_inode->i_sb);
  struct vtfs_name* name;
  struct inode* rel_inode = d_inode(child_dentry);
  if (!rel_inode)
    return -ENOMEM;

  mutex_lock(&info->lock);
  list_for_each_entry(name, &info->names, list) {
    if (rel_inode->i_ino == name->target && !strcmp(name->name, child_dentry->d_name.name)) {
      list_del(&name->list);
      mutex_unlock(&info->lock);
      kfree(name);
      d_drop(child_dentry);
      drop_nlink(rel_inode);
      iput(rel_inode);
      return 0;
    }
  }

  mutex_unlock(&info->lock);
  return 0;
}

static struct dentry* vtfs_mkdir(
    struct mnt_idmap* idmap, struct inode* dir, struct dentry* dentry, umode_t mode
) {
  struct vtfs_fs_info* info = VTFS_SB(dir->i_sb);
  struct vtfs_object* obj;
  struct vtfs_name* name;
  struct inode* new_inode;
  (void)idmap;

  name = kzalloc(sizeof(*name), GFP_KERNEL);
  obj = kzalloc(sizeof(*obj), GFP_KERNEL);

  if (!obj || !name)
    return ERR_PTR(-ENOMEM);

  strscpy(name->name, dentry->d_name.name, sizeof(name->name));

  name->parent = dir->i_ino;
  obj->mode = mode | S_IFDIR;

  mutex_lock(&info->lock);
  name->target = info->next_ino;
  obj->ino = info->next_ino++;

  new_inode = vtfs_get_inode(dir->i_sb, NULL, obj->mode, obj->ino);
  if (!new_inode) {
    mutex_unlock(&info->lock);
    kfree(obj);
    kfree(name);
    return ERR_PTR(-ENOMEM);
  }

  list_add_tail(&name->list, &info->names);
  list_add_tail(&obj->list, &info->objects);
  inc_nlink(dir);
  mutex_unlock(&info->lock);

  d_add(dentry, new_inode);

  return NULL;
}

static int vtfs_rmdir(
    struct inode* parent_inode, struct dentry* child_dentry

) {
  struct vtfs_fs_info* info = VTFS_SB(parent_inode->i_sb);
  struct vtfs_object *obj, *tmp;
  struct vtfs_name *name, *nametmp;
  bool empty = true;

  struct inode* rl_inode = d_inode(child_dentry);

  if (!rl_inode)
    return -ENOENT;
  if (!S_ISDIR(rl_inode->i_mode))
    return -ENOTDIR;

  mutex_lock(&info->lock);

  list_for_each_entry(name, &info->names, list) {
    if (name->parent == rl_inode->i_ino) {
      empty = false;
      break;
    }
  }

  if (!empty) {
    mutex_unlock(&info->lock);
    return -ENOTEMPTY;
  }

  list_for_each_entry_safe(obj, tmp, &info->objects, list) {
    if (obj->ino == rl_inode->i_ino) {
      list_del(&obj->list);
      mutex_unlock(&info->lock);

      list_for_each_entry_safe(name, nametmp, &info->names, list) {
        if (name->parent == parent_inode->i_ino && name->target == rl_inode->i_ino) {
          list_del(&name->list);
          kfree(name);
        }
      }

      drop_nlink(rl_inode);
      drop_nlink(parent_inode);
      iput(rl_inode);
      return 0;
    }
  }

  mutex_unlock(&info->lock);
  return -ENOENT;
}

struct inode_operations vtfs_inode_ops = {
    .lookup = vtfs_lookup,
    .create = vtfs_create,
    .unlink = vtfs_unlink,
    .link = vtfs_link,
    .mkdir = vtfs_mkdir,
    .rmdir = vtfs_rmdir,
};
