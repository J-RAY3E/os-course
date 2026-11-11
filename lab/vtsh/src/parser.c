/*
    First
*/
#include<string.h>
#include<stdio.h>
#include<stdlib.h>
#include<unistd.h>

char **split(char *stroke){
    char **tokens = malloc(100 * sizeof(char *));
    int counter = 0;
    char *token = strtok(stroke, " \t\r\n");

    while (token != NULL && counter < 99) {
        tokens[counter] = token;
        counter++;
        token = strtok(NULL, " \t\r\n");
    }

    for (int i = 0; i < counter; i++) {
        printf("tokens[%d] = %s\n", i, tokens[i]);
    }
    tokens[counter] = NULL;
    return tokens;
}


// split pipe/or/and  so two  commands at least  return a matrix of pointers 
int is_pipe(char **tokens){

    for(int i = 0;tokens[i] != NULL; i++){
        if(strcmp(tokens[i],"|") == 0){
            return i;
        }
    }

    return -1;
}