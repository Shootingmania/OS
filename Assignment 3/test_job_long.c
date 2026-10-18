#include "dummy_main.h"
#include <stdio.h>

int dummy_main(int argc, char **argv) {
    (void)argc; (void)argv;
    printf("Starting Long Job (Multi-slice CPU loop)\n");
    fflush(stdout);

    //long loop to run across 3-5 time slices
    volatile unsigned long long count = 0;
    for (count = 0; count < 5000000000ULL; count++);

    printf("Long Job finished!\n");
    fflush(stdout);
    return 0;
}