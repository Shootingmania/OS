CC=gcc
CFLAGS= -Wall -Wextra -g -pthread
#default target builds both main executables and test jobs
all: simple-shell simple-scheduler test_job1 test_job2 test_job_long test_job_quick

simple-shell: simple_shell.c 
	$(CC) $(CFLAGS) simple_shell.c -o simple-shell

simple-scheduler: simple_scheduler.c 
	$(CC) $(CFLAGS) simple_scheduler.c -o simple-scheduler

#building user test executables using dummy_main.h

test_job1: test_job1.c dummy_main.h
	$(CC) $(CFLAGS) test_job1.c -o test_job1

test_job2: test_job2.c dummy_main.h
	$(CC) $(CFLAGS) test_job2.c -o test_job2

test_job_long: test_job_long.c dummy_main.h
	$(CC) $(CFLAGS) test_job_long.c -o test_job_long

test_job_quick: test_job_quick.c dummy_main.h
	$(CC) $(CFLAGS) test_job_quick.c -o test_job_quick

clean:
	rm -f simple-shell simple-scheduler test_job1 test_job2 test_job_long test_job_quick
