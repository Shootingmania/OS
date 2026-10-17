#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <semaphore.h>

#define SHM_NAME "shm"
#define MAX_LINE 1024
#define MAX_ARGS 64
#define MAX_SIZE 50
#define MAX_HISTORY 75


//stucture matching simple_scheduler.c 
struct Process{
      int pid;
      bool submit;                        //status set by shell once pid/command are filled in
      bool queue;                         //set by scheculer when job is in ready queue
      bool completed;                     //status set by scheduler once job finishes
      char command[MAX_SIZE+1];
      unsigned long execution_time;       //time slices spent running 
      unsigned long wait_time;            //time slices spent waiting 
      unsigned long completion_time;      //time slice spent execution + wait
};

struct history_struct{
      int history_count,ncpu,tslice;
      volatile int term;
      volatile int sched_done;
      sem_t mutex;
      struct Process history[MAX_HISTORY];
};

static struct history_struct *table=NULL;
static int shm_fd=-1;

static void lock_table(void){
      while(sem_wait(&table->mutex)==-1){
            if(errno != EINTR){
                  perror("sem_wait");
                  exit(EXIT_FAILURE);
            }
      }
}

static void unlock_table(void){
      if(sem_post(&table->mutex)==-1){
            perror("sem_post");
            exit(EXIT_FAILURE);
      }
}

char* read_user_input(void) {
    char* line = NULL;
    size_t buff_size = 0;
    if (getline(&line, &buff_size, stdin) == -1) {
        if (feof(stdin)) {
            free(line);
            return NULL; // Handled as EOF (Ctrl+D)
        } else {
            perror("SimpleShell: Read input failed");
            free(line);
            exit(EXIT_FAILURE);
        }
    }
    line[strcspn(line, "\r\n")] = 0;
    return line;
}

int parse_line(char *line, char **args) {
    int position = 0;
    char *token = strtok(line, " \t\r\n\a");
    while (token != NULL) {
        args[position++] = token;
        token = strtok(NULL, " \t\r\n\a");
    }
    args[position] = NULL;
    return position;
}