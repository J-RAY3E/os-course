/*
 * kernel_shim.h — mínimo conjunto de APIs del kernel mapeadas a POSIX.
 *
 * Permite compilar ../source/http.c TAL CUAL en user-space:
 *   gcc -I shim -o test_http test_http.c
 * No modifica http.c ni simula su lógica: solo sustituye las primitivas
 * del kernel (sockets, kmalloc, printk, kstrtoint, ...) por equivalentes
 * de libc/POSIX.
 */
#ifndef VTFS_KERNEL_SHIM_H
#define VTFS_KERNEL_SHIM_H

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define GFP_KERNEL 0
#define KERN_INFO ""
/* printk(fmt, ...) en el kernel: KERN_INFO se concatena con el formato y no
   ocupa un parámetro separado, por eso el macro es totalmente variádico. */
#define printk(...) printf(__VA_ARGS__)

static int init_net; /* para que &init_net sea una expresión válida */

struct kvec {
  void *iov_base;
  size_t iov_len;
};
struct sockaddr_unsized; /* http.c hace cast a este tipo (kernel 6.x+) */

struct socket {
  int fd;
};

static inline void *kmalloc(size_t n, int flags) {
  (void)flags;
  return malloc(n);
}
static inline void *kzalloc(size_t n, int flags) {
  (void)flags;
  return calloc(1, n);
}
static inline void kfree(void *p) { free(p); }

static inline int kstrtoint(const char *s, unsigned int base, int *out) {
  char *end;
  long v = strtol(s, &end, (int)base);
  if (end == s) return -EINVAL;
  *out = (int)v;
  return 0;
}

static inline int sock_create_kern(void *net, int family, int type, int proto,
                                   struct socket **out) {
  (void)net;
  int fd = socket(family, type, proto);
  if (fd < 0) return -1;
  struct socket *s = malloc(sizeof(*s));
  if (!s) {
    close(fd);
    return -ENOMEM;
  }
  s->fd = fd;
  *out = s;
  return 0;
}

static inline int kernel_connect(struct socket *s, const void *addr,
                                 socklen_t len, int flags) {
  (void)flags;
  return connect(s->fd, (const struct sockaddr *)addr, len);
}

static inline int kernel_sendmsg(struct socket *s, struct msghdr *msg,
                                 struct kvec *vec, size_t num, size_t len) {
  (void)msg;
  (void)num;
  return (int)send(s->fd, vec->iov_base, len, 0);
}

static inline int kernel_recvmsg(struct socket *s, struct msghdr *msg,
                                 struct kvec *vec, size_t num, size_t len,
                                 int flags) {
  (void)msg;
  (void)num;
  (void)flags;
  return (int)recv(s->fd, vec->iov_base, len, 0);
}

static inline void kernel_sock_shutdown(struct socket *s, int how) {
  shutdown(s->fd, how);
}

static inline void sock_release(struct socket *s) {
  close(s->fd);
  free(s);
}

#endif /* VTFS_KERNEL_SHIM_H */
