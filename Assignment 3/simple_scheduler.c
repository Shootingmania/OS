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

/* Make a queue able to hold `slots` elements. A ring buffer needs one spare
 * cell to tell "full" from "empty", hence capacity = slots + 1. */
static bool queue_init(struct queue *q, int slots){
    q->head = q->tail = q->curr = 0;
    q->capacity = slots + 1;
    q->table = calloc(q->capacity, sizeof *q->table);
    return q->table != NULL;
}
 
static void queue_destroy(struct queue *q){
    free(q->table);
    q->table = NULL;
}
 
static bool queue_empty(struct queue *q){
    return q->head == q->tail; 
}
 
static int next_head(struct queue *q){
    if (q->head == q->capacity - 1) {
        return 0;
    }else{
        return q->head + 1;
    }
}
 
static int next_tail(struct queue *q){
    if(q->tail == q->capacity - 1){
        return 0;
    }else{
        return q->tail+1;
    }
}
 
static bool queue_full(struct queue *q){
    return next_tail(q) == q->head; 
}

/* Insert at the REAR. Returns false on overflow. */
static bool enqueue(struct queue *q, struct Process *proc){
    if (queue_full(q)) {
        fprintf(stderr, "scheduler: queue overflow\n");
        return false;
    }
    q->table[q->tail] = proc;
    q->tail = next_tail(q);
    q->curr++;
    return true;
}
 
//Remove from the FRONT and return it (NULL if the queue is empty).
static struct Process *dequeue(struct queue *q){
    if (queue_empty(q)) return NULL;
    struct Process *proc = q->table[q->head];
    q->head = next_head(q);
    q->curr--;
    return proc;
}

// i-th element counted from the front (0 <= i < q->curr), without removing
static struct Process *queue_at(struct queue *q, int i){
    return q->table[(q->head + i) % q->capacity];
}

static void lock(void){
    while (sem_wait(&table->mutex) == -1){
        if (errno != EINTR){
            perror("sem_wait"); exit(1); 
        }
    }
}
 
static void unlock(void){
    if (sem_post(&table->mutex) == -1){
        perror("sem_post"); exit(1); 
    }
}

static char proc_state(int pid){
    char path[64], buf[512];
    snprintf(path, sizeof path, "/proc/%d/stat", pid);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = '\0';
    char *rp = strrchr(buf, ')');     // command name may contain spaces
    if (!rp || rp[1] != ' ') return 0;
    return rp[2];
}
 
static bool is_alive(int pid){
    char s = proc_state(pid);
    return s != 0 && s != 'Z' && s != 'X';
}
 
static void finish_job(struct Process *p){
    p->completed = true;
    p->queue = false;
    p->completion_time = p->execution_time + p->wait_time;
    if (p->completion_time == 0) p->completion_time = 1;  // min 1 x TSLICE
}
 
static void sleep_until(struct timespec *t){
    int r;
    while ((r = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, t, NULL)) != 0) {
        if (r != EINTR){
            errno = r; perror("clock_nanosleep"); exit(1); 
        }
    }
}
 
static void add_ms(struct timespec *t, int ms){
    t->tv_sec  += ms / 1000;
    t->tv_nsec += (long)(ms % 1000) * 1000000L;
    if (t->tv_nsec >= 1000000000L){
        t->tv_sec++; t->tv_nsec -= 1000000000L; 
    }
}

static void schedule_tick(void)
{
    struct Process *p;
 
    //Everybody still waiting in the ready queue waited one full slice.
    for (int i = 0; i < ready_q.curr; i++)
        queue_at(&ready_q, i)->wait_time++;
 
    //Stop the jobs that were running; finished ones are retired, the rest go to the REAR of the ready queue.
    while ((p = dequeue(&running_q)) != NULL){
        p->execution_time++;
        if (!is_alive(p->pid)) {
            finish_job(p);
        } else if (kill(p->pid, SIGSTOP) == -1) {
            if (errno == ESRCH) finish_job(p);
            else perror("kill(SIGSTOP)");
        } else {
            enqueue(&ready_q, p);
        }
    }
 
    //Newly submitted jobs join the rear. A job is only admitted once it has actually stopped itself (state 'T'), so SIGCONT can never be lost by arriving before the job reached raise(SIGSTOP). */
    for (int i = 0; i < table->history_count; i++) {
        p = &table->history[i];
        if (!p->submit || p->completed || p->queue) continue;
        char s = proc_state(p->pid);
        if (s == 'T') {
            if (enqueue(&ready_q, p)) p->queue = true;
        } else if (s == 0 || s == 'Z' || s == 'X') {
            finish_job(p);            /* died before it was ever scheduled */
        }                             /* else: not stopped yet, retry later */
    }
 
    //Dispatch up to NCPU jobs from the FRONT of the ready queue.
    while (running_q.curr < ncpu_g && !queue_empty(&ready_q)) {
        p = dequeue(&ready_q);
        if (!is_alive(p->pid)) { finish_job(p); continue; }
        if (kill(p->pid, SIGCONT) == -1) {
            if (errno == ESRCH) { finish_job(p); continue; }
            perror("kill(SIGCONT)");
        }
        enqueue(&running_q, p);
    }
}
 
//True when the shell asked us to quit AND every submitted job is done.
static bool can_terminate(void){
    if (!table->term) return false;
    if (!queue_empty(&ready_q) || !queue_empty(&running_q)) return false;
    for (int i = 0; i < table->history_count; i++)
        if (table->history[i].submit && !table->history[i].completed)
            return false;
    return true;
}

int main(void)
{
    // The daemon must survive Ctrl+C aimed at the shell; shell tells us to quit through table->term instead of a signal.
    signal(SIGINT, SIG_IGN);
 
    int fd = shm_open(SHM_NAME, O_RDWR, 0666);
    if (fd == -1) { perror("shm_open"); return 1; }
    table = mmap(NULL, sizeof(struct history_struct), PROT_READ | PROT_WRITE,
                 MAP_SHARED, fd, 0);
    if (table == MAP_FAILED) { perror("mmap"); close(fd); return 1; }
    close(fd);                        // mapping stays valid
 
    ncpu_g = table->ncpu;
    int tslice = table->tslice;
    if (ncpu_g <= 0 || tslice <= 0) {
        fprintf(stderr, "scheduler: invalid NCPU (%d) or TSLICE (%d)\n",
                ncpu_g, tslice);
        return 1;
    }
 
    // Ready queue can hold every job the table can ever contain; the running queue holds at most NCPU jobs.
    if (!queue_init(&ready_q, MAX_HISTORY) || !queue_init(&running_q, ncpu_g)) {
        perror("calloc");
        return 1;
    }
 
    // Single background instance, regardless of NCPU.
    if (daemon(1, 1) == -1) { perror("daemon"); return 1; }
 
    struct timespec next;
    clock_gettime(CLOCK_MONOTONIC, &next);
    for (;;) {
        add_ms(&next, tslice);
        sleep_until(&next);           // off the CPU until the slice ends
 
        lock();
        schedule_tick();
        if (can_terminate()) {
            table->sched_done = 1;    // shell may now print the statistics
            unlock();
            break;
        }
        unlock();
    }
 
    queue_destroy(&running_q);
    queue_destroy(&ready_q);
    munmap(table, sizeof(struct history_struct));
    return 0;                         // shell owns/destroys the semaphore
}