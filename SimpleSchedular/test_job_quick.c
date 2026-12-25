#include "dummy_main.h"
#include <stdio.h>

int dummy_main(int argc, char **argv) {
    (void)argc; (void)argv;
    printf("Quick job running and exiting immediately.\n");
    fflush(stdout);
    return 0;
}