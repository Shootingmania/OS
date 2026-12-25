#ifndef DUMMY_MAIN_H
#define DUMMY_MAIN_H

#include <stdio.h>
#include <unistd.h>
#include <signal.h>

int dummy_main(int argc, char **argv);

int main(int argc, char **argv) {
    /* Stop execution immediately upon start until SimpleScheduler sends SIGCONT */
    raise(SIGSTOP);

    printf("\n");
    fflush(stdout);
    
    int ret = dummy_main(argc, argv);
    return ret;
}

#define main dummy_main

#endif