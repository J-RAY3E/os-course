#ifndef RESOLVER_H
#define RESOLVER_H

#include "parser.h"

/* Returns a heap allocated executable path, or NULL when command is not found.
 */
char* resolve_path(const char* command);
int resolve_ast(const AstNode* root);

#endif
