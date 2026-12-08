#ifndef BUILTINS_H
#define BUILTINS_H

#include <stddef.h>

/* Initializes the shell root used by cd and by the prompt. */
void builtins_init(void);

/* Writes the interactive prompt (vtsh:~> , vtsh:~/sub> , ...). */
void builtins_prompt(char* buffer, size_t size);

/* Builtin commands. Return the command status (0 on success). */
int builtin_cd(char** argv);
int builtin_ulimit(char** argv);
int builtin_exit(char** argv);

/* Exit state shared with the AST executor and main(). */
int shell_exit_requested(void);
int shell_exit_status(void);

#endif
