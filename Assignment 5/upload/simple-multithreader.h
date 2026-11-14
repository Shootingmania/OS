#include <iostream>
#include <list>
#include <functional>
#include <stdlib.h>
#include <cstring>
#include <algorithm>
#include <chrono>
#include <stdio.h>
#include <pthread.h>

int user_main(int argc, char **argv);


//Argument handed to each worker Pthread.
struct ThreadArg {
  std::function<void(int)> *body;  // work to run, takes the thread id
  int tid;                         // id of this thread in [0, numThreads)
};

// Pthread entry point: just runs the body for this thread id.
static void *thread_entry(void *p) {
  ThreadArg *arg = static_cast<ThreadArg *>(p);
  (*arg->body)(arg->tid);
  return NULL;
}

//Splits [low, high) into numThreads nearly-equal contiguous chunks (remainder iterations are spread over the first chunks) and returns the sub-range [start, end) owned by thread 'tid'. May be empty.
static void get_chunk(int low, int high, int numThreads, int tid,
                      int &start, int &end) {
  int total = high - low;
  int base = total / numThreads;
  int rem = total % numThreads;
  start = low + tid * base + std::min(tid, rem);
  end = start + base + (tid < rem ? 1 : 0);
}

int user_main(int argc, char **argv);

/* Demonstration on how to pass lambda as parameter.
 * "&&" means r-value reference. You may read about it online.
 */
void demonstration(std::function<void()> && lambda) {
  lambda();
}

int main(int argc, char **argv) {
  /* 
   * Declaration of a sample C++ lambda function
   * that captures variable 'x' by value and 'y'
   * by reference. Global variables are by default
   * captured by reference and are not to be supplied
   * in the capture list. Only local variables must be 
   * explicity captured if they are used inside lambda.
   */
  int x=5,y=1;
  // Declaring a lambda expression that accepts void type parameter
  auto /*name*/ lambda1 = /*capture list*/[/*by value*/ x, /*by reference*/ &y](void) {
    /* Any changes to 'x' will throw compilation error as x is captured by value */
    y = 5;
    std::cout<<"====== Welcome to Assignment-"<<y<<" of the CSE231(A) ======\n";
    /* you can have any number of statements inside this lambda body */
  };
  // Executing the lambda function
  demonstration(lambda1); // the value of x is still 5, but the value of y is now 5

  int rc = user_main(argc, argv);
 
  auto /*name*/ lambda2 = [/*nothing captured*/]() {
    std::cout<<"====== Hope you enjoyed CSE231(A) ======\n";
    /* you can have any number of statements inside this lambda body */
  };
  demonstration(lambda2);
  return rc;
}

#define main user_main


