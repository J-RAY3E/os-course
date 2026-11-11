#ifndef __EXECUTE_H
#define __EXECUTE_H

int execute_command(const char *command,char *const argv[]);
int execute_pipe(const char *command1, char *const argv1[], const char *command2, char *const argv2[]);

#endif
