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
    if (is_pipe(tokens) != -1){

      char*** command_list = resolve_pipe(tokens);

      if (command_list == NULL){
        printf("could no resolve pipe");
        continue;
      }

      char* pipe_resolved_path_1 = resolve_path(command_list[0][0]);
      char* pipe_resolved_path_2 = resolve_path(command_list[1][0]);

      if (pipe_resolved_path_1 != NULL) {
        printf("Resolved path: %s\n", pipe_resolved_path_1);
      }

      if (pipe_resolved_path_2 != NULL) {
        printf("Resolved path: %s\n", pipe_resolved_path_2);
      }

      for (int i = 0; command_list[0][i] != NULL; i++) {
        printf("command_list[0][%d] = %s\n", i, command_list[0][i]);
      }

      for (int i = 0; command_list[1][i] != NULL; i++) {
        printf("command_list[1][%d] = %s\n", i, command_list[1][i]);
      }

      execute_pipe(pipe_resolved_path_1,command_list[0],pipe_resolved_path_2,command_list[1]);

      free(pipe_resolved_path_1);
      free(pipe_resolved_path_2);
      free(command_list);

      continue;
    }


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