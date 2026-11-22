#include "resolver.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "builtins.h"
#include "execute.h"
#include "parser.h"
#include "process_manager.h"

char* resolve_path(const char* command) {
  if (!command || !*command)
    return NULL;
  if (strchr(command, '/'))
    return access(command, X_OK) == 0 ? strdup(command) : NULL;

  const char* path = getenv("PATH");
  if (!path)
    return NULL;
  const char* part = path;
  while (1) {
    const char* end = strchr(part, ':');
    size_t dir_len = end ? (size_t)(end - part) : strlen(part);
    size_t needed = dir_len + strlen(command) + 2;
    char* candidate = malloc(needed);
    if (!candidate)
      return NULL;
    if (dir_len == 0)
      snprintf(candidate, needed, "./%s", command);
    else
      snprintf(candidate, needed, "%.*s/%s", (int)dir_len, part, command);
    if (access(candidate, X_OK) == 0)
      return candidate;
    free(candidate);
    if (!end)
      break;
    part = end + 1;
  }
  return NULL;
}

int resolve_ast(const AstNode* root) {
  if (!root)
    return -1;

  switch (root->type) {
    case OP_COMMAND: {
      if (strcmp(root->argv[0], "exit") == 0) {
        return builtin_exit(root->argv);
      } else if (strcmp(root->argv[0], "ulimit") == 0) {
        return builtin_ulimit(root->argv);
      } else if (strcmp(root->argv[0], "cd") == 0) {
        return builtin_cd(root->argv);
      }

      char* path = resolve_path(root->argv[0]);
      if (!path) {
        printf("Command not found\n");
        return 127;
      }
      int status = execute_command(path, root->argv);
      free(path);
      return status;
    }
    case OP_AND: {
      int status = resolve_ast(root->left);

      if (shell_exit_requested())
        return shell_exit_status();
      if (status != 0)
        return status;

      status = resolve_ast(root->right);
      return shell_exit_requested() ? shell_exit_status() : status;
    }
    case OP_OR: {
      int status = resolve_ast(root->left);

      if (shell_exit_requested())
        return shell_exit_status();
      if (status == 0)
        return status;

      status = resolve_ast(root->right);
      return shell_exit_requested() ? shell_exit_status() : status;
    }
    case OP_SEQUENCE: {
      (void)resolve_ast(root->left);

      if (shell_exit_requested())
        return shell_exit_status();
      int status = resolve_ast(root->right);
      return shell_exit_requested() ? shell_exit_status() : status;
    }
    case OP_BACKGROUND: {
      sigset_t block, old;
      sigemptyset(&block);
      sigaddset(&block, SIGCHLD);
      sigprocmask(SIG_BLOCK, &block, &old);

      pid_t pid = fork();
      if (pid < 0) {
        sigprocmask(SIG_SETMASK, &old, NULL);
        perror("fork");
        return -1;
      }
      if (pid == 0) {
        sigprocmask(SIG_SETMASK, &old, NULL);
        signal(SIGCHLD, SIG_DFL);
        int status = resolve_ast(root->left);
        _exit(status);
      }

      job_register(pid);
      sigprocmask(SIG_SETMASK, &old, NULL);
      return 0;
    }
  }
  return -1;
}
