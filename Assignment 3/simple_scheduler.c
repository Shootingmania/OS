#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <semaphore.h>

#define SHM_NAME "shm"
#define MAX_SIZE 50
#define MAX_HISTORY 75

struct Process {
    int  pid;
    bool submit;      //set by shell once pid/command are filled in
    bool queue;       //scheduler's Job: job has been put into the ready queue
    bool completed;   // scheduler's Job: job has terminated
    char command[MAX_SIZE + 1];
    unsigned long execution_time;   // slices spent running   (x TSLICE)     
    unsigned long wait_time;        // slices spent waiting   (x TSLICE)     
    unsigned long completion_time;  // execution + wait, >= 1 (x TSLICE)     
};

struct history_struct {
    int history_count, ncpu, tslice;      // tslice in milliseconds          
    volatile int term;        // shell -> scheduler: shell is exiting        
    volatile int sched_done;  // scheduler -> shell: all jobs finished       
    sem_t mutex;              // process-shared, initialised by the shell    
    struct Process history[MAX_HISTORY];
};

static struct history_struct *table;
 
struct queue {
    int head, tail, capacity, curr;   //curr = number of stored elements
    struct Process **table;
};

static bool queue_init(struct queue *q, int slots);
static void queue_destroy(struct queue *q);
static bool queue_empty(struct queue *q);
static bool queue_full(struct queue *q);
static int  next_head(struct queue *q);
static int  next_tail(struct queue *q);
static bool enqueue(struct queue *q, struct Process *proc);
static struct Process *dequeue(struct queue *q);
static struct Process *queue_at(struct queue *q, int i);

static struct history_struct *table;
static struct queue ready_q;     /* processes waiting for a CPU          */
static struct queue running_q;   /* processes running in this time slice */
static int ncpu_g;

