#include "builtins.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

static char initial_root[PATH_MAX];
static int initial_root_ready = 0;

static int exit_status = 0;
static int exit_requested = 0;

static void ensure_root(void) {
  if (initial_root_ready)
    return;
  if (getcwd(initial_root, sizeof initial_root) == NULL) {
    initial_root[0] = '\0';
  }
  initial_root_ready = 1;
}

void builtins_init(void) {
  ensure_root();
}

static int path_is_inside_root(const char* path) {
  ensure_root();
  if (initial_root[0] == '\0')
    return 1;
  if (strcmp(initial_root, "/") == 0)
    return 1;

  size_t root_len = strlen(initial_root);
  if (strncmp(path, initial_root, root_len) != 0)
    return 0;
  return path[root_len] == '\0' || path[root_len] == '/';
}

static int build_cd_target(const char* arg, char* target, size_t size) {
  ensure_root();
  char cwd[PATH_MAX];
  int written;

  if (arg == NULL || strcmp(arg, "~") == 0) {
    written = snprintf(target, size, "%s", initial_root);
  } else if (strncmp(arg, "~/", 2) == 0) {
    written = snprintf(target, size, "%s/%s", initial_root, arg + 2);
  } else if (arg[0] == '/') {
    written = snprintf(target, size, "%s", arg);
  } else {
    if (getcwd(cwd, sizeof cwd) == NULL) {
      perror("cd: getcwd");
      return -1;
    }
    written = snprintf(target, size, "%s/%s", cwd, arg);
  }

  if (written < 0 || (size_t)written >= size) {
    fprintf(stderr, "cd: path too long\n");
    return -1;
  }
  return 0;
}

int builtin_cd(char** argv) {
  const char* arg = argv[1];
  char target[PATH_MAX];
  char resolved[PATH_MAX];
  char oldpwd[PATH_MAX];
  char cwd[PATH_MAX];

  if (build_cd_target(arg, target, sizeof target) != 0)
    return 1;

  if (realpath(target, resolved) == NULL) {
    fprintf(stderr, "cd: %s: %s\n", arg ? arg : "~", strerror(errno));
    return 1;
  }
  if (!path_is_inside_root(resolved)) {
    fprintf(stderr, "cd: %s: outside the shell root\n", arg ? arg : "~");
    return 1;
  }

  if (getcwd(oldpwd, sizeof oldpwd) == NULL) {
    oldpwd[0] = '\0';
  }
  if (chdir(resolved) != 0) {
    perror("cd");
    return 1;
  }

  if (getcwd(cwd, sizeof cwd) != NULL) {
    if (oldpwd[0] != '\0')
      setenv("OLDPWD", oldpwd, 1);
    setenv("PWD", cwd, 1);
  }
  return 0;
}

void builtins_prompt(char* buffer, size_t size) {
  ensure_root();
  char cwd[PATH_MAX];

  if (getcwd(cwd, sizeof cwd) == NULL || initial_root[0] == '\0') {
    snprintf(buffer, size, "vtsh> ");
    return;
  }

  if (strcmp(initial_root, "/") == 0) {
    snprintf(buffer, size, "vtsh:%s> ", cwd);
    return;
  }

  size_t root_len = strlen(initial_root);
  if (strcmp(cwd, initial_root) == 0) {
    snprintf(buffer, size, "vtsh:~> ");
  } else if (
      strncmp(cwd, initial_root, root_len) == 0 && cwd[root_len] == '/'
  ) {
    snprintf(buffer, size, "vtsh:~%s> ", cwd + root_len);
  } else {
    snprintf(buffer, size, "vtsh:%s> ", cwd);
  }
}

static void print_fsize(const struct rlimit* rl, int soft, int hard) {
  if (soft) {
    printf("soft limit: ");
    if (rl->rlim_cur == RLIM_INFINITY)
      puts("unlimited");
    else
      printf("%llu\n", (unsigned long long)rl->rlim_cur);
  }
  if (hard) {
    printf("hard limit: ");
    if (rl->rlim_max == RLIM_INFINITY)
      puts("unlimited");
    else
      printf("%llu\n", (unsigned long long)rl->rlim_max);
  }
}

int builtin_ulimit(char** argvs) {
  const int R_LIMIT = RLIMIT_FSIZE;
  int do_soft = 0, do_hard = 0;
  const char* val = NULL;

  for (int i = 1; argvs[i]; i++) {
    if (argvs[i][0] == '-' && argvs[i][1]) {
      for (char* p = argvs[i] + 1; *p; p++) {
        switch (*p) {
          case 'S':
            do_soft = 1;
            break;
          case 'H':
            do_hard = 1;
            break;
          case 'f':
            break;
          default:
            fprintf(stderr, "ulimit: invalid option -- '%c'\n", *p);
            return 1;
        }
      }
    } else {
      val = argvs[i];
    }
  }

  if (!do_soft && !do_hard) {
    do_soft = 1;
    do_hard = 1;
  }

  struct rlimit rl;
  if (getrlimit(R_LIMIT, &rl) < 0) {
    perror("ulimit: getrlimit");
    return 1;
  }

  if (!val) {
    print_fsize(&rl, do_soft, do_hard);
    return 0;
  }

  rlim_t v;
  if (strcmp(val, "unlimited") == 0) {
    v = RLIM_INFINITY;
  } else {
    char* end;
    errno = 0;
    unsigned long long x = strtoull(val, &end, 10);
    if (val[0] == '-' || val[0] == '\0' || *end != '\0' || errno) {
      fprintf(stderr, "ulimit: %s: invalid number\n", val);
      return 1;
    }
    v = x;
  }

  if (do_soft)
    rl.rlim_cur = v;
  if (do_hard)
    rl.rlim_max = v;

  if (rl.rlim_cur != RLIM_INFINITY && rl.rlim_max != RLIM_INFINITY &&
      rl.rlim_cur > rl.rlim_max) {
    fprintf(stderr, "ulimit: soft limit cannot exceed hard limit\n");
    return 1;
  }

  if (setrlimit(R_LIMIT, &rl) < 0) {
    perror("ulimit: setrlimit");
    return 1;
  }

  return 0;
}

int shell_exit_requested(void) {
  return exit_requested;
}
int shell_exit_status(void) {
  return exit_status;
}

int builtin_exit(char** argvs) {
  int code = 0;

  if (argvs[1]) {
    if (argvs[2]) {
      fprintf(stderr, "exit: too many arguments\n");
      return 1;
    }

    char* end;
    errno = 0;
    long val = strtol(argvs[1], &end, 10);
    if (errno != 0 || end == argvs[1] || *end != '\0') {
      fprintf(stderr, "exit: %s: numeric argument required\n", argvs[1]);
      exit_status = 2;
      exit_requested = 1;
      return 2;
    }

    code = (int)(val & 0xFF);
  }

  exit_requested = 1;
  exit_status = code;

  return code;
}
