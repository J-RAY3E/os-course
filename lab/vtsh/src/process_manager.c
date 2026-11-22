#include <errno.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>

#define MAX_JOBS 64

static struct {
  pid_t pid;
  int used;
  int status;
  int done;

} jobs[MAX_JOBS];

void job_register(pid_t pid) {
  for (int i = 0; i < MAX_JOBS; i++) {
    if (!jobs[i].used) {
      jobs[i].pid = pid;
      jobs[i].used = 1;
      jobs[i].status = 0;
      jobs[i].done = 0;

      return;
    }
  }
}

void take_children_processes(int numsing) {
  (void)numsing;
  int saved = errno;
  for (int i = 0; i < MAX_JOBS; i++) {
    if (!jobs[i].used)
      continue;
    int st;
    pid_t r = waitpid(jobs[i].pid, &st, WNOHANG);
    if (r == jobs[i].pid) {
      jobs[i].used = 0;
      jobs[i].status = st;
      jobs[i].done = 1;
    } else if (r < 0 && errno == ECHILD) {
      jobs[i].used = 0;
      jobs[i].done = 1;
    }
  }
  errno = saved;
}