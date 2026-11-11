#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int execute_command(const char *command,char *const argv[]){
    // this function will be executed by the child process
    int pid;
    pid = fork();

    if (pid < 0){
        perror("fork failed");
        return -1;
    }

    if (pid == 0) {
        //child process
        execv(command,argv);
    }
    else {
        //parent process
        int status;
        waitpid(pid,&status,0);
        return WEXITSTATUS(status);

    }

}

int execute_pipe(const char *command1, char *const argv1[], const char *command2, char *const argv2[]){

    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("pipe failed");
        return -1;
    }

    int pid1 = fork();
    if (pid1 < 0){
        perror("fork failed");
        return -1;
    }

    if (pid1 == 0) {
        //child process 1
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);
        execv(command1, argv1);
    }

    int pid2 = fork();
    if (pid2 < 0){
        perror("fork failed");
        return -1;
    }

    if (pid2 == 0) {
        //child process 2
        close(pipefd[1]);
        dup2(pipefd[0], STDIN_FILENO);
        close(pipefd[0]);
        execv(command2, argv2);
    }

    close(pipefd[0]);
    close(pipefd[1]);

    int status1, status2;
    waitpid(pid1, &status1, 0);
    waitpid(pid2, &status2, 0);
    return WEXITSTATUS(status2);

}

int execute_background_process(const char *command,char *const argv[]){
    
}