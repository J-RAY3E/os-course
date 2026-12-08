#ifndef PARSER_H
#define PARSER_H

#include <stddef.h>

typedef enum { OP_COMMAND, OP_AND, OP_OR, OP_BACKGROUND, OP_SEQUENCE } Operator;

typedef struct {
  Operator operator;
  size_t position; /* Character offset in the original command string. */
} OperatorInfo;

typedef struct {
  OperatorInfo* operatorlist;
  size_t size;
} OperatorList;

typedef struct AstNode {
  Operator type;
  struct AstNode* left;
  struct AstNode* right;
  char** argv; /* Used by OP_COMMAND; NULL-terminated. */
} AstNode;

/* split() is only for the text of a command; it does not split operators. */
char** split(const char* command);
void free_tokens(char** tokens);

/* Scans operators in the original line, outside quotes; positions are char
 * offsets. */
OperatorList* get_operators(const char* line);
void free_operator_list(OperatorList* operators);

/* Builds an AST for the half-open character range [start, end) in stroke. */
AstNode* getAst(
    const OperatorList* operators, const char* stroke, size_t start, size_t end
);
void free_ast(AstNode* root);

#endif
