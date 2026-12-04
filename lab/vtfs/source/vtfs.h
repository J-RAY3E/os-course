#ifndef VTFS_H
#define VTFS_H

#include <linux/fs.h>
#include <linux/fs_context.h>
#include <linux/fs_dirent.h>
#include <linux/init.h>
#include <linux/list.h>
#include <linux/mnt_idmapping.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/printk.h>
#include <linux/slab.h>
#include <linux/string.h>

#define MODULE_NAME "vtfs"

#define LOG(fmt, ...) pr_info("[" MODULE_NAME "]: " fmt, ##__VA_ARGS__)
#define VTFS_NAME_MAX 64

struct vtfs_object {
  struct list_head list;
  ino_t ino;
  char* data;
  umode_t mode;
  size_t size;
};

struct vtfs_name {
  struct list_head list;
  ino_t parent;
  char name[VTFS_NAME_MAX];
  ino_t target;
};

struct vtfs_fs_info {
  struct list_head objects;
  struct list_head names;
  struct mutex lock;
  ino_t next_ino;
};

static inline struct vtfs_fs_info* VTFS_SB(struct super_block* sb) {
  return sb->s_fs_info;
}

/* Tablas definidas en las otras unidades de traduccion */
extern struct inode_operations vtfs_inode_ops;
extern const struct file_operations vtfs_dir_ops;
extern const struct file_operations vtfs_file_ops;
extern const struct super_operations vtfs_super_ops;

/* Funciones compartidas */
struct inode* vtfs_get_inode(
    struct super_block* sb, const struct inode* dir, umode_t mode, int i_ino
);
struct vtfs_object* vtfs_seed_object(
    struct super_block* sb,
    ino_t ino,
    ino_t parent,
    char* name,
    umode_t mode,
    char* data,
    size_t size
);

#endif /* VTFS_H */
