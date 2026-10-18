#include <stdio.h>
#include "dummy_main.h"

int main(int argc,char **argv){
      (void)argc;
      (void)argv;
      printf("Starting Test Job 2(Shorter CPU loop)\n");

      for(volatile long i=0;i<200000000;i++);
      printf("Test job2 finished\n");
      return 0;
}