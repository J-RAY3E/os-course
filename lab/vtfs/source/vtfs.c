#include "vtfs.h"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("secs-dev");
MODULE_DESCRIPTION("A simple FS kernel module");

static int vtfs_fill_supper(struct super_block* sb, struct fs_context* fc) {
  struct vtfs_fs_info* info;
  struct inode* inode;

  info = kzalloc(sizeof(*info), GFP_KERNEL);
  if (!info)
    return -ENOMEM;

  INIT_LIST_HEAD(&info->objects);
  INIT_LIST_HEAD(&info->names);

  mutex_init(&info->lock);

  info->next_ino = 100;
  sb->s_fs_info = info;
  sb->s_op = &vtfs_super_ops;

  inode = vtfs_get_inode(sb, NULL, S_IFDIR | 0777, 1000);
  if (!inode)
    goto err_free;

  sb->s_root = d_make_root(inode);

  if (sb->s_root == NULL) {
    goto err_free;
  }

  vtfs_seed_object(sb, 200, 1000, "dir", S_IFDIR | 0777, NULL, 0);
  vtfs_seed_object(sb, 101, 1000, "test.txt", S_IFREG | 0777, "hello world", 11);
  return 0;

err_free:
  mutex_destroy(&info->lock);
  kfree(info);
  sb->s_fs_info = NULL;
  return -ENOMEM;
}

static int vtfs_get_tree(struct fs_context* fc) {
  return get_tree_nodev(fc, vtfs_fill_supper);
}

static const struct fs_context_operations vtfs_context_ops = {
    .get_tree = vtfs_get_tree,
};

static int vtfs_init_fs_context(struct fs_context* fc) {
  fc->ops = &vtfs_context_ops;
  return 0;
}

static void vtfs_kill_sb(struct super_block* sb) {
  kill_anon_super(sb);
}

// create file system config
struct file_system_type vtfs_fs_type = {
    .owner = THIS_MODULE,
    .name = "vtfs",
    .init_fs_context = vtfs_init_fs_context,
    .kill_sb = vtfs_kill_sb
};

static int __init vtfs_init(void) {
  LOG("VTFS joined the kernel\n");
  if (register_filesystem(&vtfs_fs_type))
    return -EINVAL;
  return 0;
}

static void __exit vtfs_exit(void) {
  LOG("VTFS left the kernel\n");
  unregister_filesystem(&vtfs_fs_type);
}

module_init(vtfs_init);
module_exit(vtfs_exit);
