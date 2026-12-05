#include "http.h"
#include "vtfs.h"
#include <linux/hex.h>

static ssize_t vtfs_read(
    struct file* filep, char __user* buffer, size_t len, loff_t* ppos

) {

  struct inode* rl_inode = file_inode(filep);
  struct vtfs_fs_info* info = VTFS_SB(rl_inode->i_sb);

  char *resp;
  char ino_str[32];
  char off_str[32];
  char len_str[32];

  int64_t code;
  size_t got;

  resp = kmalloc(len + 64, GFP_KERNEL);
  if (!resp)
    return -ENOMEM;

  snprintf(ino_str, sizeof(ino_str),"%lu",(unsigned long)rl_inode->i_ino);
  snprintf(off_str, sizeof(off_str),"%lu",(unsigned long)*ppos);
  snprintf(len_str, sizeof(len_str),"%lu",(unsigned long)len);
  
  code = vtfs_http_call(info->token, "read", resp, len + 64, 6,
                "ino", ino_str,
                "len", len_str,
                "offset",off_str 
  );

  if(code != 0 ){
      kfree(resp);
      return -EIO;
  }

  if (*ppos >= i_size_read(rl_inode)) {
      kfree(resp);
      return 0;
  }

  /* resp contiene solo el payload: el int64 de estado ya lo devolvió
     vtfs_http_call() */
  got = min(len,(size_t)i_size_read(rl_inode)-*ppos);

  if(copy_to_user(buffer, resp, got)){
    kfree(resp);
    return -EFAULT;
  }
  kfree(resp);
  *ppos += got;
  return got;
}

static ssize_t vtfs_write(struct file* filep, const char __user* buffer, size_t len, loff_t* ppos) {
  struct inode* inode = file_inode(filep);
  struct vtfs_fs_info* info = VTFS_SB(inode->i_sb);

  char *tmp;
  char *hex;

  char resp[64];
  char ino_str[32];
  char off_str[32];
  char len_str[32];
  int64_t code;


  tmp = kmalloc(len, GFP_KERNEL);
  if (!tmp)
    return -ENOMEM;

  if(copy_from_user(tmp, buffer,len)){
    kfree(tmp);
    return -EFAULT;
  }

  hex = kmalloc(2 * len + 1, GFP_KERNEL);
  if (!hex) {
    kfree(tmp);
    return -ENOMEM;
  }

  char *end =bin2hex(hex,tmp,len);
  *end = '\0';

  snprintf(ino_str, sizeof(ino_str),"%lu",(unsigned long)inode->i_ino);
  snprintf(off_str, sizeof(off_str),"%lu",(unsigned long)*ppos);
  snprintf(len_str, sizeof(len_str),"%lu",(unsigned long)len);

  
  code = vtfs_http_call(info->token, "write", resp, sizeof(resp), 8,
                "ino", ino_str,
                "len", len_str,
                "offset",off_str,
                "data", hex
  );

  if(code != 0 ){
      kfree(hex);
      kfree(tmp);
      return -EIO;
  }

  i_size_write(inode, max_t(loff_t,i_size_read(inode), *ppos + len));

  kfree(hex);
  kfree(tmp);
  *ppos += len;
  return len;
}

static int vtfs_fsync(
  struct file *filep,
  loff_t start,
  loff_t end,
  int datasync
){
  struct inode *inode = file_inode(filep);
  struct vtfs_fs_info *info = VTFS_SB(inode->i_sb);
  char resp[16];
  int64_t code = 0;
  code = vtfs_http_call(info->token, "flush", resp,sizeof(resp),0);

  return code == 0 ? 0: - EIO ;
}

const struct file_operations vtfs_file_ops = {
    .read = vtfs_read,
    .write = vtfs_write,
    .fsync = vtfs_fsync,
};
