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

static void vtfs_put_super(struct super_block* sb) {
  struct vtfs_fs_info* info = VTFS_SB(sb);

  mutex_lock(&info->lock);

  kfree(info->token);

  mutex_unlock(&info->lock);
  mutex_destroy(&info->lock);

  kfree(info);
  sb->s_fs_info = NULL;
}


const struct super_operations vtfs_super_ops = {
    .put_super = vtfs_put_super,
};
