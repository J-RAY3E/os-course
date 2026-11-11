/*
    Valid Command, Valid ARGS -> Return Absolute bin
*/
#include<string.h>
#include<stdlib.h>
#include<unistd.h>
#include<stdio.h>
#include "parser.h"

char* resolve_path(char* command){
    // this function will return the absolute path of the command if it is valid
    // if not it will return NULL
    if (command == NULL || command[0] == '\0'){
        return NULL;
    }

    if(strchr(command,'/') != NULL){
        // command contains a slash, so it is a path
        if (access(command,X_OK) == 0){
            return strdup(command);
        } else {
            return NULL;
        }
    }

    char* path = getenv("PATH");
    char* path_copy = strdup(path);
    char* token = strtok(path_copy,":");
    while (token != NULL){
        char* full_path = malloc(strlen(token) + strlen(command) + 2);
        sprintf(full_path,"%s/%s",token,command);
        if (access(full_path,X_OK) == 0){
            free(path_copy);
            return full_path;
        }

        free(full_path);
        token = strtok(NULL,":");
    }
    free(path_copy);
    return NULL;
}
int resolve_logical_or(char argv[]) {
    for (int i = 0; argv[i] != '\0'; i++) {
        if (argv[i] == '|' && argv[i + 1] == '|') {
            return i;
        }
    }
    return 0;
}

int resolve_logical_and(char argv[]) {
    for (int i = 0; argv[i] != '\0'; i++) {
        if (argv[i] == '&' && argv[i + 1] == '&') {
            return i;
        }
    }
    return 0;
}
//takes a array

char*** resolve_pipe(char** argv){

    int idx_pipe =  is_pipe(argv);

    if (idx_pipe == -1)
        return NULL;

    // suport max 2 processes in the pipe - test pourposes
    char*** comands_list = malloc(3 * sizeof(*comands_list));

    for (int i=0; i < 2; i ++){
        comands_list[i] = malloc(5 * sizeof(*comands_list[i]));
    }

    int n_c = 0;
    int poss = 0;

    for(int i = 0; argv[i] != NULL; i++){
        if (idx_pipe == i) {
            comands_list[n_c][poss] = NULL;
            n_c ++;
            poss = 0;
            continue;
        }
        comands_list[n_c][poss++] = argv[i];
    }

    return comands_list;

}
