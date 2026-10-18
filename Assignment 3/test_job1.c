#include <stdio.h>
#include "dummy_main.h"

int main(int argc, char **argv){
      (void)argc;
      (void)argv;
      printf("Starting Test Job 1(Heavy CPU loop)\n");

      for(volatile long i=0;i<400000000;i++);
      printf("Test job1 finished\n");
      return 0;
}