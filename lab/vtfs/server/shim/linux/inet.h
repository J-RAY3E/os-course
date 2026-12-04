/* Sustituye a <linux/inet.h> del kernel solo durante la compilación del test. */
#ifndef VTFS_SHIM_LINUX_INET_H
#define VTFS_SHIM_LINUX_INET_H
#include <arpa/inet.h>
static inline unsigned int in_aton(const char *s) {
  return (unsigned int)inet_addr(s);
}
#endif
