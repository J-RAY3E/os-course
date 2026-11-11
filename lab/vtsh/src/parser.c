/*
    First
*/
#include<string.h>
#include<stdio.h>
#include<stdlib.h>

char **split(char *stroke){
    char **tokens = malloc(100 * sizeof(char *));
    int counter = 0;
    char *token = strtok(stroke, " \t\r\n");

    while (token != NULL && counter < 99) {
        tokens[counter] = token;
        counter++;
        token = strtok(NULL, " \t\r\n");
    }

    tokens[counter] = NULL;
    return tokens;
}
