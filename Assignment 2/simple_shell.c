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
    double duration_ms;  //time for total duration
}CommandHistory;

CommandHistory history[MAX_HISTORY];
int history_count=0;   // counting the status and is also used to print history

//initialize the functions
void shell_loop();
char* read_user_input();
int execute_command(char **args,char *full_cmd_str);
int parse_line(char *line,char **args);
int execute_pipeline(char *line, char *original_line);
void handle_sigint(int sig);


//to read input from user
char* read_user_input(){
    char* line=NULL;    //Buffer pointer
    size_t buff_size=0; //Size of the buffer
    if(getline(&line,&buff_size,stdin)==-1){
        //getline() returns -1 on EOF or on error
        if(feof(stdin)){
            free(line);
            exit(0);
        }
        else{
            //report it and exit with failure
            perror("SimpleShell: Read input failed");
            free(line);
            exit(EXIT_FAILURE);
        }
    }
    line[strcspn(line,"\r\n")] = 0;
    return line;
}

//to parse command into arguments
int parse_line(char *line,char **args){
    int position=0;  //Index of the next free slot in args
    char *token = strtok(line, " \t\r\n\a");
    while(token!=NULL){
        args[position++]=token;  //Save pointer to this token
        token=strtok(NULL," \t\r\n\a");
    }
    args[position]=NULL;
    return position;  //Number of arguments found
}

//to execute a command
//Returns 1 so the main shell loop keeps running.
int execute_command(char **args,char *full_cmd_str){
    //Empty input- there is nothing to run
    if(args[0]==NULL){
        return 1;
    }

    if(strcmp(args[0],"history")==0){
        printf("\n--Command History--\n");
        for(int i=0;i<history_count;i++){
            printf("%d. %s\n",i+1,history[i].command); // 1-based numbering
        
        }
        printf("---------------------\n\n");

        //record the 'history' command itself in the log
        if(history_count<MAX_HISTORY){       //so that it does not overflow
            strncpy(history[history_count].command,full_cmd_str,MAX_LINE-1);
            history[history_count].pid=getpid(); //The shell's own PID (no child)
            strncpy(history[history_count].start_time_str,"N/A",63);
            history[history_count].duration_ms=0.0;
            history_count++;
        }
        return 1;
    }
    // Get the start time as a readable string
    struct timespec start,end;
    clock_gettime(CLOCK_MONOTONIC,&start);  //Monotonic clock: unaffected by system time changes

    time_t now=time(NULL); //Seconds since the epoch
    struct tm *tm_info=localtime(&now); //Convert to local broken-down time
    char time_buf[64];
    strftime(time_buf,sizeof(time_buf),"%Y-%m-%d %H:%M:%S",tm_info);

    // Create a child process
    pid_t pid=fork();

    if(pid==0){
        //this is a child process
        // Replace this process with the requested program.
        if(execvp(args[0],args)==-1){
            perror("SimpleShell:Execution failed");
        }
        exit(EXIT_FAILURE);
    }else if(pid<0){
        // fork() failed
        perror("SimpleShell: Fork failed");
    }else{
        //this is the parent process
        int status;
        waitpid(pid,&status,0);

        // Stop the timer and compute elapsed time in milliseconds
        clock_gettime(CLOCK_MONOTONIC,&end);
        double duration=(end.tv_sec-start.tv_sec)*1000.0+(end.tv_nsec-start.tv_nsec)/1000000.0;

        // Save this command's details in the history log
        if(history_count<MAX_HISTORY){
            strncpy(history[history_count].command,full_cmd_str,MAX_LINE-1);
            history[history_count].pid=pid;
            strncpy(history[history_count].start_time_str,time_buf,63);
            history[history_count].duration_ms=duration;
            history_count++;
        }
    }
    return 1; // Tell the main loop to continue
}


// Execute pipeline
// 'original_line' is the untouched text saved to history.
int execute_pipeline(char *line, char *original_line) {
    char *cmds[MAX_ARGS];
    int num_cmds = 0;

    // Split the line on '|' into individual commands
    char *token = strtok(line, "|");
    while (token != NULL) {
        cmds[num_cmds++] = token;
        token = strtok(NULL, "|");
    }

    // No pipe present: run as a normal single command
    if (num_cmds == 1) {
        char *args[MAX_ARGS];
        parse_line(cmds[0], args);
        return execute_command(args, original_line);
    }

    // Create num_cmds-1 pipes. Each pipe needs 2 fds: [read end, write end]
    int pipefds[2 * (num_cmds - 1)];
    for (int i = 0; i < (num_cmds - 1); i++) {
        if (pipe(pipefds + i * 2) < 0) {
            perror("SimpleShell: Pipe failed");
            return 1;
        }
    }
    
    // Start timing the whole pipeline
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    // Record the wall-clock start time as a readable string
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_buf[64];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);

    pid_t last_pid = 0;

    // Fork one child per command
    for (int i = 0; i < num_cmds; i++) {
        char *args[MAX_ARGS];
        parse_line(cmds[i], args);

        pid_t pid = fork();
        if (pid == 0) {
            if (i != 0) {
                dup2(pipefds[(i - 1) * 2], STDIN_FILENO);
            }
            if (i != num_cmds - 1) {
                dup2(pipefds[i * 2 + 1], STDOUT_FILENO);
            }
            for (int j = 0; j < 2 * (num_cmds - 1); j++) {
                close(pipefds[j]);
            }
            // Replace the child with the requested program
            if (execvp(args[0], args) == -1) {
                perror("SimpleShell: Pipeline exec failed");
            }
            exit(EXIT_FAILURE);
        }
        last_pid = pid;
    }

    //Parent: close all its copies of the pipe ends
    for (int i = 0; i < 2 * (num_cmds - 1); i++) {
        close(pipefds[i]);
    }

    //Wait for all children to finish
    for (int i = 0; i < num_cmds; i++) {
        int status;
        wait(&status);
    }

    // Stop timing and compute elapsed milliseconds
    clock_gettime(CLOCK_MONOTONIC, &end);
    double duration = (end.tv_sec - start.tv_sec) * 1000.0 + 
                      (end.tv_nsec - start.tv_nsec) / 1000000.0;

    
    // Log the entire pipeline as ONE history entry
    if (history_count < MAX_HISTORY) {
        strncpy(history[history_count].command, original_line, MAX_LINE - 1);
        history[history_count].pid = last_pid;
        strncpy(history[history_count].start_time_str, time_buf, 63);
        history[history_count].duration_ms = duration;
        history_count++;
    }

    return 1;
}

// SIGINT (Ctrl+C) handler: prints the execution history table, then exits.
void handle_sigint(int sig) {
    (void)sig;
    printf("\n\n=================================================================\n");
    printf("               SIMPLESHELL EXECUTION METRICS HISTORY             \n");
    printf("=================================================================\n");
    printf("%-5s | %-25s | %-8s | %-20s | %-12s\n", "No.", "Command", "PID", "Start Time", "Duration(ms)");
    printf("-----------------------------------------------------------------\n");

    for (int i = 0; i < history_count; i++) {
        printf("%-5d | %-25.25s | %-8d | %-20s | %-12.2f\n",
               i + 1,
               history[i].command,
               history[i].pid,
               history[i].start_time_str,
               history[i].duration_ms);
    }
    printf("=================================================================\n");
    printf("Exiting SimpleShell. Goodbye!\n");
    exit(0);
}

// Main read-parse-execute loop of the shell
void shell_loop(void) {
    char *line;
    int status = 1; // Loop continues while this is non-zero


    signal(SIGINT, handle_sigint);

    do {
        printf("iiitd@group5:~$ "); // Show prompt
        fflush(stdout);
        line = read_user_input();

        if (strlen(line) > 0) { // Ignore empty input
            char line_copy[MAX_LINE];
            char original_line[MAX_LINE];
            strcpy(line_copy, line);
            strcpy(original_line, line);

            status = execute_pipeline(line_copy, original_line);
        }
        free(line);// Release the getline buffer
    } while (status);
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    shell_loop();// Run the shell
    return 0;
}