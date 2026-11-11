#ifndef RESOLVER_H
#define RESOLVER_H

char* resolve_path(char* command);

int resolve_logical_or(char argv[]);
int resolve_logical_and(char argv[]);

char*** resolve_pipe(char** argv);

#endif