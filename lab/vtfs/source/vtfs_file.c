#include "vtfs.h"

static ssize_t vtfs_read(
    struct file* filep, char __user* buffer, size_t len, loff_t* ppos

) {
  struct inode* rl_inode = file_inode(filep);
  struct vtfs_object* obj;
  struct vtfs_fs_info* info = VTFS_SB(rl_inode->i_sb);
  char* src;
  size_t size, n;

  mutex_lock(&info->lock);
  list_for_each_entry(obj, &info->objects, list) {
    if (obj->ino == rl_inode->i_ino) {
      size = obj->size;
      src = obj->data;

      break;
    }
  }

  mutex_unlock(&info->lock);
  if (*ppos >= size) {
    return 0;
  }
  n = min(len, size - *ppos);

  if (copy_to_user(buffer, src + *ppos, n))
    return -EFAULT;

  *ppos += n;
  return n;
}

static ssize_t vtfs_write(struct file* filep, const char __user* buffer, size_t len, loff_t* ppos) {
  struct inode* inode = file_inode(filep);
  struct vtfs_fs_info* info = VTFS_SB(inode->i_sb);
  struct vtfs_object* obj;
  size_t new_size;
  char *tmp, *new_data;

  tmp = kmalloc(len, GFP_KERNEL);

  if (!tmp)
    return -ENOMEM;

  if (copy_from_user(tmp, buffer, len)) {
    kfree(tmp);
    return -EFAULT;
  }

  mutex_lock(&info->lock);

  list_for_each_entry(obj, &info->objects, list) if (obj->ino == inode->i_ino) break;

  new_size = max_t(size_t, obj->size, *ppos + len);
  new_data = krealloc(obj->data, new_size ?: 1, GFP_KERNEL);
  if (!new_data) {
    mutex_unlock(&info->lock);
    kfree(tmp);
    return -ENOMEM;
  }
  obj->data = new_data;
  memcpy(obj->data + *ppos, tmp, len);
  obj->size = new_size;
  i_size_write(inode, new_size);
  mutex_unlock(&info->lock);
  kfree(tmp);
  *ppos += len;
  return len;
}

const struct file_operations vtfs_file_ops = {
    .read = vtfs_read,
    .write = vtfs_write,
};
