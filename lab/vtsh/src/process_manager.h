#ifndef PROC_MANAGER
#define PROC_MANAGER

#include <sys/types.h>

void job_register(pid_t pid);
void take_children_processes(int numsing);

#endif
