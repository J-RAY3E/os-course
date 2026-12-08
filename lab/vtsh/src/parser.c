#include "parser.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static int push_token(
    char*** tokens,
    size_t* count,
    size_t* capacity,
    const char* word,
    size_t length
) {
  if (*count + 1 >= *capacity) {
    size_t next = *capacity ? *capacity * 2 : 8;
    char** grown = realloc(*tokens, next * sizeof(**tokens));
    if (!grown)
      return 0;
    *tokens = grown;
    *capacity = next;
  }
  char* copy = malloc(length + 1);
  if (!copy)
    return 0;
  memcpy(copy, word, length);
  copy[length] = '\0';
  (*tokens)[(*count)++] = copy;
  (*tokens)[*count] = NULL;
  return 1;
}

void free_tokens(char** tokens) {
  if (!tokens)
    return;
  for (size_t i = 0; tokens[i]; i++)
    free(tokens[i]);
  free(tokens);
}

/* Split one command into argv words. Operators are ordinary characters here. */
char** split(const char* command) {
  if (!command)
    return NULL;
  char** tokens = NULL;
  size_t count = 0, capacity = 0, word_capacity = 32, word_length = 0;
  char* word = malloc(word_capacity);
  int single_quote = 0, double_quote = 0, started = 0;
  if (!word)
    return NULL;

  for (size_t i = 0;; i++) {
    char c = command[i];
    if (c == '\0' ||
        (!single_quote && !double_quote && isspace((unsigned char)c))) {
      if (c == '\0' && (single_quote || double_quote))
        goto fail;
      if (started && !push_token(&tokens, &count, &capacity, word, word_length))
        goto fail;
      word_length = 0;
      started = 0;
      if (c == '\0')
        break;
      continue;
    }
    if (!double_quote && c == '\'') {
      single_quote = !single_quote;
      started = 1;
      continue;
    }
    if (!single_quote && c == '"') {
      double_quote = !double_quote;
      started = 1;
      continue;
    }

    if (word_length + 1 >= word_capacity) {
      size_t next = word_capacity * 2;
      char* grown = realloc(word, next);
      if (!grown)
        goto fail;
      word = grown;
      word_capacity = next;
    }
    word[word_length++] = c;
    started = 1;
  }

  free(word);
  if (!tokens)
    tokens = calloc(1, sizeof(*tokens));
  return tokens;

fail:
  free(word);
  free_tokens(tokens);
  return NULL;
}

static int add_operator(
    OperatorList* list, size_t* capacity, Operator op, size_t position
) {
  if (list->size == *capacity) {
    size_t next = *capacity ? *capacity * 2 : 8;
    OperatorInfo* grown = realloc(list->operatorlist, next * sizeof(*grown));
    if (!grown)
      return 0;
    list->operatorlist = grown;
    *capacity = next;
  }
  list->operatorlist[list->size++] = (OperatorInfo){op, position};
  return 1;
}

OperatorList* get_operators(const char* line) {
  if (!line)
    return NULL;
  OperatorList* list = calloc(1, sizeof(*list));
  if (!list)
    return NULL;
  size_t capacity = 0;
  int single_quote = 0, double_quote = 0;

  for (size_t i = 0; line[i]; i++) {
    char c = line[i];
    if (!double_quote && c == '\'') {
      single_quote = !single_quote;
      continue;
    }
    if (!single_quote && c == '"') {
      double_quote = !double_quote;
      continue;
    }
    if (single_quote || double_quote)
      continue;

    Operator op;
    size_t width = 1;
    if (c == '&' && line[i + 1] == '&') {
      op = OP_AND;
      width = 2;
    } else if (c == '|' && line[i + 1] == '|') {
      op = OP_OR;
      width = 2;
    } else if (c == '&')
      op = OP_BACKGROUND;
    else if (c == ';')
      op = OP_SEQUENCE;
    else
      continue;

    if (!add_operator(list, &capacity, op, i)) {
      free_operator_list(list);
      return NULL;
    }
    i += width - 1;
  }
  return list;
}

void free_operator_list(OperatorList* operators) {
  if (!operators)
    return;
  free(operators->operatorlist);
  free(operators);
}

static int get_operator_precedence(const OperatorInfo* info) {
  if (!info)
    return -1;
  switch (info->operator) {
    case OP_COMMAND:
      return -1;
    case OP_AND:
    case OP_OR:
      return 2;
    case OP_BACKGROUND:
    case OP_SEQUENCE:
      return 3;
  }
  return -1;
}

static OperatorInfo* find_root_operator(
    const OperatorList* operatorList, size_t start, size_t end
) {
  if (!operatorList)
    return NULL;
  OperatorInfo* root = NULL;
  int max_precedence = -1;

  for (size_t i = 0; i < operatorList->size; i++) {
    OperatorInfo* candidate = &operatorList->operatorlist[i];
    if (candidate->position < start || candidate->position >= end)
      continue;

    int precedence = get_operator_precedence(candidate);
    if (precedence > max_precedence) {
      root = candidate;
      max_precedence = precedence;
    } else if (
        precedence == max_precedence && candidate->operator != OP_SEQUENCE &&
        candidate->operator != OP_BACKGROUND
    ) {
      /* Rightmost tie for left-associative logical operators. */
      root = candidate;
    }
    /* Keep the leftmost ';' or '&': they separate command-list entries. */
  }
  return root;
}

static char* get_segment(const char* stroke, size_t start, size_t end) {
  if (!stroke || end < start)
    return NULL;
  size_t length = end - start;
  char* buffer = malloc(length + 1);
  if (!buffer)
    return NULL;
  memcpy(buffer, stroke + start, length);
  buffer[length] = '\0';
  return buffer;
}

static int has_nonspace(const char* stroke, size_t start, size_t end) {
  for (size_t i = start; i < end; i++) {
    if (!isspace((unsigned char)stroke[i]))
      return 1;
  }
  return 0;
}

static size_t operator_width(Operator op) {
  return (op == OP_AND || op == OP_OR) ? 2 : 1;
}

void free_ast(AstNode* node) {
  if (!node)
    return;
  free_ast(node->left);
  free_ast(node->right);
  if (node->type == OP_COMMAND)
    free_tokens(node->argv);
  free(node);
}

AstNode* getAst(
    const OperatorList* operatorList,
    const char* stroke,
    size_t start,
    size_t end
) {
  if (!stroke || end < start)
    return NULL;

  OperatorInfo* op = find_root_operator(operatorList, start, end);

  /* Base case: this segment contains one command, so split() can make argv. */
  if (!op) {
    char* buffer = get_segment(stroke, start, end);
    if (!buffer)
      return NULL;
    char** argv = split(buffer);
    free(buffer);
    if (!argv || !argv[0]) {
      free_tokens(argv);
      return NULL;
    }

    AstNode* command = calloc(1, sizeof(*command));
    if (!command) {
      free_tokens(argv);
      return NULL;
    }
    command->type = OP_COMMAND;
    command->argv = argv;
    return command;
  }

  size_t after_operator = op->position + operator_width(op->operator);
  if (after_operator > end)
    return NULL;

  /* A trailing ';' or '&' is valid and applies only to the left side. */
  if ((op->operator == OP_SEQUENCE || op->operator == OP_BACKGROUND) &&
      !has_nonspace(stroke, after_operator, end)) {
    AstNode* left = getAst(operatorList, stroke, start, op->position);
    if (!left || op->operator == OP_SEQUENCE)
      return left;

    AstNode* background = calloc(1, sizeof(*background));
    if (!background) {
      free_ast(left);
      return NULL;
    }
    background->type = OP_BACKGROUND;
    background->left = left;
    return background;
  }

  if (!has_nonspace(stroke, start, op->position) ||
      !has_nonspace(stroke, after_operator, end))
    return NULL;

  AstNode* root = calloc(1, sizeof(*root));
  if (!root)
    return NULL;

  if (op->operator == OP_BACKGROUND) {
    /* `a & b` means sequence(background(a), b). */
    root->type = OP_SEQUENCE;
    root->left = calloc(1, sizeof(*root->left));
    if (!root->left) {
      free(root);
      return NULL;
    }
    root->left->type = OP_BACKGROUND;
    root->left->left = getAst(operatorList, stroke, start, op->position);
    root->right = getAst(operatorList, stroke, after_operator, end);
    if (!root->left->left || !root->right) {
      free_ast(root);
      return NULL;
    }
    return root;
  }

  root->type = op->operator;
  root->left = getAst(operatorList, stroke, start, op->position);
  root->right = getAst(operatorList, stroke, after_operator, end);
  if (!root->left || !root->right) {
    free_ast(root);
    return NULL;
  }
  return root;
}
