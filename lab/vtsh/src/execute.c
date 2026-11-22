#include "execute.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int exit_status(int status) {
  if (WIFEXITED(status))
    return WEXITSTATUS(status);
  if (WIFSIGNALED(status))
    return 128 + WTERMSIG(status);
  return 1;
}

static int wait_for(pid_t pid) {
  int status;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno == EINTR)
      continue;
    perror("waitpid");
    return -1;
  }
  return exit_status(status);
}

long get_time(struct timespec* tn) {
  clock_gettime(CLOCK_MONOTONIC, tn);
  return tn->tv_sec * 1000000000L + tn->tv_nsec;
}

int execute_command(const char* command, char* const argv[]) {
  if (!command || !argv || !argv[0])
    return -1;
  struct timespec start, end;
  long s = get_time(&start);

  pid_t pid = fork();
  if (pid < 0) {
    perror("fork");
    return -1;
  }

  if (pid == 0) {
    signal(SIGINT, SIG_DFL);
    execv(command, argv);
    perror("execv");
    _exit(127);
  }

  int status = wait_for(pid);
  long e = get_time(&end);
  fprintf(stderr, "Time: %.3f ms\n", (e - s) / 1e6);
  return status;
}
