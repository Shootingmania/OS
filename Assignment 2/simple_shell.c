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

//to execute a command

int execute_command(char **args,char *full_cmd_str){
    if(args[0]==NULL){
        return 1;
    }

    if(strcmp(args[0],"history")==0){
        printf("\n--Command History--\n");
        for(int i=0;;i<history_count;i++){
            printf("%d. %s\n",i+1,history[i].command);
        
        }
        printf("---------------------\n\n");

        if(history_count<MAX_HISTORY){
            strncpy(history[history_count].command,full_cmd_str,MAX_LINE-1);
            history[history_count].pid=getpid();
            strncpy(history[history_count].start_time_str,"N/A",63);
            history[history_count].duration_ms=0.0;
            history_count++;1
        }
        return 1;
    }
    struct timespec start,end;
    clock_gettime(CLOCK_MONOTONIC,&start);

    time_t now=time(NULL);
    struct tm *tm_info=localtime(&now);
    char time_buf[64];
    strftime(time_buf,sizeof(time_buf),"%Y-%m-%d %H:%M:%S",tm_info);

    pid_t pid=fork();

    if(pid==0){
        //this is a child process
        if(execvp(args[0],args)==-1){
            perror("SimpleShell:Execution failed");
        }
        exit(EXIT_FAILURE);
    }else if(pid<0){
        perror("SimpleShell: Fork failed");
    }else{
        //this is the parent process
        int status;
        waitpid(pid,&status,0);

        clock_gettime(CLOCK_MONOTONIC,&end);
        double duration=(end.tv_sec-start.tv_sec)*1000.0+(end.tv_nsec-start.tv_nsec)/1000000.0;

        if(history_count<MAX_HISTORY){
            strncpy(history[history_count].command,full_cmd_str,MAX_LINE-1);
            history[history_count].pid=pid;
            strncpy(history[history_count].start_time_str,time_buf,63);
            history[history_count].duration_ms=duration;
            history_count++;
        }
    }
    return 1;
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