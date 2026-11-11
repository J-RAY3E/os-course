#include<stdio.h>
#include<string.h>
#include<stdlib.h>

#include "parser.h"
#include "resolver.h"
#include "execute.h"

int main() {

  printf("Hello, world!\n");

  char str[100];

  while (1) {
    printf(">");
    fflush(stdout);

    if (fgets(str, sizeof(str), stdin) == NULL)
      break;

    str[strcspn(str, "\r\n")] = '\0';

    if (str[0] == '\0')
      continue;

    if (strcmp(str, "exit") == 0)
      break;

    char **tokens = split(str);
    if (tokens == NULL || tokens[0] == NULL)
      continue;

    //just pipe implementation for testing purposes

    char *resolved_path = resolve_path(tokens[0]);

    if (resolved_path != NULL) {
      printf("Resolved path: %s\n", resolved_path);

      execute_command(resolved_path, tokens);

      free(resolved_path);
    } else {
      printf("Command not found: %s\n", tokens[0]);
    }

    free(tokens);
  }

  return 0;
}