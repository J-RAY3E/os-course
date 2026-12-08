#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "builtins.h"
#include "parser.h"
#include "process_manager.h"
#include "resolver.h"

int main(void) {
  setvbuf(stdin, NULL, _IONBF, 0);
  builtins_init();

  signal(SIGINT, SIG_IGN);
  struct sigaction act = {0};
  sigemptyset(&act.sa_mask);
  act.sa_flags = SA_RESTART | SA_NOCLDSTOP;
  act.sa_handler = take_children_processes;

  sigaction(SIGCHLD, &act, NULL);

  char line[4096];
  char prompt[PATH_MAX + 32];

  for (;;) {
    if (isatty(STDIN_FILENO)) {
      builtins_prompt(prompt, sizeof prompt);
    } else {
      snprintf(prompt, sizeof prompt, "vtsh> ");
    }
    fputs(prompt, stdout);
    fflush(stdout);

    if (!fgets(line, sizeof(line), stdin))
      break;
    if (!strchr(line, '\n') && !feof(stdin)) {
      int ch;
      while ((ch = getchar()) != '\n' && ch != EOF) {
      }
    }
    line[strcspn(line, "\r\n")] = '\0';

    OperatorList* operators = get_operators(line);
    if (!operators) {
      fprintf(stderr, "Could not parse command\n");
      continue;
    }

    AstNode* root = getAst(operators, line, 0, strlen(line));

    if (!root) {
      if (line[0] != '\0')
        fprintf(stderr, "Syntax error\n");
    } else {
      (void)resolve_ast(root);
      free_ast(root);
    }

    free_operator_list(operators);

    if (shell_exit_requested()) {
      return shell_exit_status();
    }
  }
  return shell_exit_status();
}
