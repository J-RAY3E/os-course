#include "http.h"
#include "vtfs.h"

// inode operations
static struct dentry* vtfs_lookup(
    struct inode* parent_inode, struct dentry* child_dentry, unsigned int flag
) {
  // dos cosas inode del directorio  y  dentry  del objeto que se esta buscando dir/file
  struct vtfs_fs_info* info = VTFS_SB(parent_inode->i_sb);

  // variables for http implementation
  char resp[64];
  char parent_str[32];
  char encoded[3 * VTFS_NAME_MAX + 1];
  int64_t code;
  u64 ino  = 0;
  u64 mode = 0;
  u64 size = 0;
  struct inode* new_inode = NULL;

  snprintf(parent_str, sizeof(parent_str),"%lu",(unsigned long)parent_inode->i_ino);
  encode((const char *)child_dentry->d_name.name,encoded);
  
  code = vtfs_http_call(info->token, "lookup", resp, sizeof(resp), 4,
                "parent", parent_str,
                "name", encoded     
  );

  if(code != 0 )
    return NULL;

  // vtfs_http_call ya extrajo el int64: resp contiene SOLO el payload <QQQ>
  memcpy(&ino, resp, 8);
  memcpy(&mode, resp + 8, 8);
  memcpy(&size, resp + 16, 8);
  
  new_inode = vtfs_get_inode(parent_inode->i_sb, NULL, mode,ino);

  if (new_inode){
    new_inode->i_size = size;
    d_add(child_dentry, new_inode);
  }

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
  struct inode* new_inode;

  char resp[32];
  char parent_str[32];
  char mode_str[32];
  char encoded[3 * VTFS_NAME_MAX + 1];
  u64 ino = 0;
  int64_t code = 0;

  (void)idmap;
  (void)excl;


  snprintf(parent_str,sizeof(parent_str),"%lu",(unsigned long)parent_inode->i_ino);
  snprintf(mode_str,sizeof(mode_str),"%lu",(unsigned long)mode);

  encode((const char *)child_dentry->d_name.name,encoded);

  code = vtfs_http_call(info->token,"mkdir", resp, sizeof(resp), 4,
                        "name",encoded,
                        "parent",parent_str,
                        "mode",mode_str
  );
  
  if(code != 0)
    return 0;

  memcpy(&ino, resp, sizeof(ino)); /* payload = <Q> ino */

  mutex_lock(&info->lock);

  new_inode = vtfs_get_inode(parent_inode->i_sb, NULL, mode, ino);

  if (!new_inode) {
    mutex_unlock(&info->lock);
    return -ENOMEM;
  }

  new_inode->i_size = 0;
  mutex_unlock(&info->lock);

  d_add(child_dentry, new_inode);

  return 0;
}

static int vtfs_link(struct dentry* old_dentry, struct inode* dir, struct dentry* new_dentry) {
  struct vtfs_fs_info* info = VTFS_SB(dir->i_sb);
  struct inode* rl_inode = d_inode(old_dentry);
  
  char resp[256];
  char parent_str[32];
  char old_ino[32];

  char encoded[3*VTFS_NAME_MAX+1];
  int64_t code = 0;

  if (S_ISDIR(rl_inode->i_mode))
    return -EPERM;
  if (dir->i_sb != old_dentry->d_sb)
    return -EXDEV;
  if (d_inode(new_dentry))
    return -EEXIST;

  snprintf(parent_str,sizeof(parent_str),"%lu", (unsigned long)dir->i_ino);
  snprintf(old_ino,sizeof(old_ino),"%lu", (unsigned long)rl_inode->i_ino);
  encode((const char *)new_dentry->d_name.name,encoded);
  
  code = vtfs_http_call(info->token, "link", resp, sizeof(resp), 6, 
                        "parent", parent_str,
                        "name", encoded,
                        "old_ino",old_ino
  );

  if(code != 0)
    return 0;
  
  
  inc_nlink(rl_inode);
  d_add(new_dentry, rl_inode);

  return 0;
}

static int vtfs_unlink(struct inode* parent_inode, struct dentry* child_dentry) {
  struct vtfs_fs_info* info = VTFS_SB(parent_inode->i_sb);
  struct inode* rel_inode = d_inode(child_dentry);

  char resp[256];
  char parent_str[32];
  char encoded[3*VTFS_NAME_MAX+1];
  int64_t code = 0;


  snprintf(parent_str,sizeof(parent_str),"%lu", (unsigned long)parent_inode->i_ino);
  encode((const char *)child_dentry->d_name.name,encoded);
  
  code = vtfs_http_call(info->token, "unlink", resp, sizeof(resp), 4, 
                        "parent", parent_str,
                        "name", encoded
  );

  if (code != 0)
    return -ENOMEM;

  d_drop(child_dentry);
  drop_nlink(rel_inode);
  iput(rel_inode);

  return 0;
}

static struct dentry* vtfs_mkdir(
    struct mnt_idmap* idmap, struct inode* dir, struct dentry* dentry, umode_t mode
) {
  struct vtfs_fs_info* info = VTFS_SB(dir->i_sb);
  struct inode* new_inode;

  char resp[32];
  char parent_str[32];
  char encoded[3 * VTFS_NAME_MAX + 1];
  u64 ino = 0;
  int64_t code = 0;
  (void)idmap;

  snprintf(parent_str,sizeof(parent_str),"%lu",(unsigned long)dir->i_ino);
  encode((const char *)dentry->d_name.name,encoded);

  code = vtfs_http_call(info->token,"mkdir", resp, sizeof(resp), 4,
                        "name",encoded,
                        "parent",parent_str
  );
  
  if(code != 0)
    return NULL;
  
  memcpy(&ino, resp, sizeof(ino)); /* payload = <Q> ino */

  mutex_lock(&info->lock);

  new_inode = vtfs_get_inode(dir->i_sb, NULL, mode,ino);
  if (!new_inode) {
    mutex_unlock(&info->lock);
    return ERR_PTR(-ENOMEM);
  }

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

  char resp[256];
  char parent_str[32];
  char encoded[3*VTFS_NAME_MAX+1];
  int64_t code = 0;


  snprintf(parent_str,sizeof(parent_str),"%lu", (unsigned long)parent_inode->i_ino);
  encode((const char *)child_dentry->d_name.name,encoded);
  
  code = vtfs_http_call(info->token, "rmdir", resp, sizeof(resp), 4, 
                        "parent", parent_str,
                        "name", encoded
  );

  if (code != 0)
    return -ENOMEM;

  struct inode* rl_inode = d_inode(child_dentry);

  if (!rl_inode)
    return -ENOENT;
  if (!S_ISDIR(rl_inode->i_mode))
    return -ENOTDIR;

  drop_nlink(rl_inode);
  drop_nlink(parent_inode);
  iput(rl_inode);
  return 0;
}

struct inode_operations vtfs_inode_ops = {
    .lookup = vtfs_lookup,
    .create = vtfs_create,
    .unlink = vtfs_unlink,
    .link = vtfs_link,
    .mkdir = vtfs_mkdir,
    .rmdir = vtfs_rmdir,
};
