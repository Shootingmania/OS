#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/types.h>

#define MAX_LINE 1024
#define MAX_ARGS 64
#define MAX_HISTORY 100

//to store history and termination data
typedef struct{
    char command[MAX_LINE];
    pid_t pid;
    char start_time_str[64];
    double duration_ms;
}CommandHistory;

CommandHistory history[MAX_HISTORY];
int history_count=0;


void shell_loop();
char* read_user_input();
int launch(char* command);
int create_process_and_run(char* command);

//to read input from user
char* read_user_input(){
    char* line=NULL;
    size_t buff_size=0;
    if(getline(&line,&buff_size,stdin)==-1){
        if(feof(stdin)){
            free(line);
            exit(0);
        }
        else{
            perror("SimpleShell: Read input failed");
            free(line);
            exit(EXIT_FAILURE);
        }
    }
    line[strcspn(line,"\n")=0];
    return line;
}

//to parse command into arguments
int parse_line(char *line,char **args){
    int position=0;
    char *token=strtok(line,"\t\r\n\a");
    while(token!=NULL){
        args[position++]=token;
        token=strtok(NULL,"\t\r\n\a");
    }
    args[position]=NULL;
    return position;
}







void shell_loop(){
    int status;
    do{
        printf("iiitd@group5:~$");
        char* command=read_user_input();
        status=launch_command();
    }while(status);
}

int launch (char *command) {
    int status;
    status = create_process_and_run(command);
    return status;
}

int main(int argc, char **argc){
    shell_loop();
    return 0;
}