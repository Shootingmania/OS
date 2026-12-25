#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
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
            if (errno == EINTR) {
                  // Interrupted by SIGCHLD when a job completed
                  free(line);
                  return NULL;
            }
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



//displaying final scheduler metrics
static void print_metrics(void) {
    printf("\n=================================================================================\n");
    printf("                       SIMPLESCHEDULER EXECUTION METRICS                         \n");
    printf("=================================================================================\n");
    printf("%-5s | %-20s | %-8s | %-18s | %-12s\n", 
           "No.", "Command", "PID", "Completion(TSLICE)", "Wait(TSLICE)");
    printf("---------------------------------------------------------------------------------\n");

    lock_table();
    for (int i = 0; i < table->history_count; i++) {
        struct Process *p = &table->history[i];
        if (p->submit) {
            printf("%-5d | %-20.20s | %-8d | %-18lu | %-12lu\n",
                   i + 1,
                   p->command,
                   p->pid,
                   p->completion_time,
                   p->wait_time);
        }
    }
    unlock_table();

    printf("=================================================================================\n");
}

void handle_sigchld(int sig) {
      (void)sig;
      int saved_errno = errno; 

      // Non-blocking wait to clean up finished child processes
      while (waitpid(-1, NULL, WNOHANG) > 0);

      errno=saved_errno;
}
void handle_sigint(int sig) {
      (void)sig;
      printf("\n[SimpleShell] Exit signal received. Waiting for remaining jobs to finish...\n");

      lock_table();
      table->term = 1; // Signal scheduler daemon to shut down once queue is clear
      unlock_table();

      // Block until scheduler confirms all submitted jobs are finished
      while (1) {
            lock_table();
            int done = table->sched_done;
            unlock_table();

            if (done) break;
            usleep(50000); // Poll every 50ms
      }

      // Print final job completion table
      print_metrics();


      sem_destroy(&table->mutex);
      munmap(table, sizeof(struct history_struct));
      if (shm_fd != -1) {
            shm_unlink(SHM_NAME);
      }

      printf("Exiting SimpleShell. Goodbye!\n");
      exit(0);
}



void shell_loop(void) {
      signal(SIGINT, handle_sigint);

      struct sigaction sa;
      sa.sa_handler = handle_sigchld;
      sigemptyset(&sa.sa_mask);
      sa.sa_flags = SA_RESTART; 
      sigaction(SIGCHLD, &sa, NULL);


      while (1) {
            printf("iiitd@group5:~$ ");
            fflush(stdout);

            char *line = read_user_input();
            if (line == NULL) { 
                  if (feof(stdin)) {
                        handle_sigint(SIGINT); // Ctrl+D pressed
                  }
                  continue;
            }

            if (strlen(line) > 0) {
                  char *args[MAX_ARGS];
                  int num_args = parse_line(line, args);

            if (args[0] != NULL) {
                  if (strcmp(args[0], "submit") == 0) {
                        if (num_args < 2) {
                              printf("Usage: submit ./executable\n");
                        } else {
                              if (access(args[1], X_OK) != 0) {
                              printf("SimpleShell: Cannot execute '%s': No such file or directory\n", args[1]);
                              free(line);
                              continue;
                              }
                              lock_table();
                              if (table->history_count >= MAX_HISTORY) {
                              printf("SimpleShell: Job queue full\n");
                              unlock_table();
                              free(line);
                              continue;
                        }
                        int idx = table->history_count++;
                        unlock_table();

                        pid_t pid = fork();
                        if (pid == 0) {
                              char *job_args[] = {args[1], NULL};
                              if (execvp(job_args[0], job_args) == -1) {
                                    perror("SimpleShell: Job execution failed");
                              }
                              exit(EXIT_FAILURE);
                        } else if (pid > 0) {
                              lock_table();
                              struct Process *p = &table->history[idx];
                              p->pid = pid;
                              strncpy(p->command, args[1], MAX_SIZE);
                              p->command[MAX_SIZE] = '\0';
                              p->execution_time = 0;
                              p->wait_time = 0;
                              p->completion_time = 0;
                              p->queue = false;
                              p->completed = false;
                              p->submit = true; // Mark ready for scheduler picking
                              unlock_table();

                              printf("[Job Submitted] PID: %d | Executable: %s\n", pid, args[1]);
                              fflush(stdout);
                        } else {
                              perror("SimpleShell: Fork failed");
                              }
                        }
                  } else {
                    printf("SimpleShell: Unknown command. Only 'submit ./executable' is supported.\n");
                  }
            }
      }
      free(line);
    }
}


int main(int argc, char **argv){
      if(argc<3){
            fprintf(stderr,"Usage: %s <NCPU> <TSLICE_MS>\n", argv[0]);
            return EXIT_FAILURE;
      }
      int ncpu=atoi(argv[1]);
      int tslice=atoi(argv[2]);

      if(ncpu<=0 || tslice <=0){
            fprintf(stderr,"SimpleShell: NCPU and TSLICE must be positive.\n");
            return EXIT_FAILURE;
      }


      //creating shared memory
      shm_unlink(SHM_NAME);
      shm_fd=shm_open(SHM_NAME,O_CREAT | O_RDWR,0666);
      if (shm_fd==-1) {
            perror("SimpleShell: shm_open failed");
            return EXIT_FAILURE;
      }

      if (ftruncate(shm_fd,sizeof(struct history_struct))==-1){
            perror("SimpleShell: ftruncate failed");
            return EXIT_FAILURE;
      }

      table=mmap(NULL,sizeof(struct history_struct),PROT_READ | PROT_WRITE,MAP_SHARED,shm_fd,0);
      if (table==MAP_FAILED) {
            perror("SimpleShell: mmap failed");
            return EXIT_FAILURE;
      }
      close(shm_fd);

      //initialising shared memory
      memset(table,0,sizeof(struct history_struct));
      table->ncpu=ncpu;
      table->tslice=tslice;
      table->term=0;
      table->sched_done=0;

      if (sem_init(&table->mutex,1,1)==-1) { 
            perror("SimpleShell: sem_init failed");
            return EXIT_FAILURE;
      }

      //launch SimpleScheduler Daemon as a separate process
      pid_t sched_pid=fork();
      if (sched_pid==0){
            char *sched_args[] = {"./simple-scheduler", NULL};
            execvp(sched_args[0], sched_args);
            perror("SimpleShell: Failed to launch ./simple_scheduler");
            exit(EXIT_FAILURE);
      }else if(sched_pid < 0){
            perror("SimpleShell:Failed to fork scheduler daemon");
            return EXIT_FAILURE;
      }

      usleep(100000); // 100ms pause to ensure daemon mapping completes

      shell_loop();

      return 0;
}