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

// Validates the arguments common to both parallel_for variants.
static void check_args(int low, int high, int numThreads) {
  if (numThreads < 1) {
    std::cerr << "parallel_for error: numThreads must be >= 1 (got "
              << numThreads << ")\n";
    exit(EXIT_FAILURE);
  }
  if (high < low) {
    std::cerr << "parallel_for error: invalid range, high (" << high
              << ") < low (" << low << ")\n";
    exit(EXIT_FAILURE);
  }
}

// Core runner shared by both parallel_for versions (avoids repetition).  Runs body(tid) for tid in [0, numThreads) on exactly numThreads threads:
// numThreads-1 new Pthreads plus the calling (main) thread for tid 0. Measures and prints the total execution time.
static void run_parallel(int numThreads, std::function<void(int)> &body) {
  auto t0 = std::chrono::steady_clock::now();

  ThreadArg *args = new ThreadArg[numThreads];
  pthread_t *tids = new pthread_t[numThreads];
  int created = 0;  // number of worker Pthreads successfully created

  for (int t = 1; t < numThreads; t++) {
    args[t].body = &body;
    args[t].tid = t;
    int rc = pthread_create(&tids[t], NULL, thread_entry, &args[t]);
    if (rc != 0) {
      std::cerr << "parallel_for error: pthread_create failed for thread "
                << t << " (code " << rc << ")\n";
      // wait for the threads already started, then abort
      for (int j = 1; j <= created; j++) pthread_join(tids[j], NULL);
      delete[] args;
      delete[] tids;
      exit(EXIT_FAILURE);
    }
    created++;
  }

  body(0);  // main thread does its share too

  for (int t = 1; t <= created; t++) {
    int rc = pthread_join(tids[t], NULL);
    if (rc != 0) {
      std::cerr << "parallel_for error: pthread_join failed for thread "
                << t << " (code " << rc << ")\n";
      exit(EXIT_FAILURE);
    }
  }

  delete[] args;
  delete[] tids;

  auto t1 = std::chrono::steady_clock::now();
  double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  std::cout << "[SimpleMultithreader] parallel_for with " << numThreads
            << " thread(s) took " << ms << " ms\n";
}

// 1-D parallel for: runs lambda(i) for every i in [low, high)
void parallel_for(int low, int high, std::function<void(int)> &&lambda,
                  int numThreads) {
  check_args(low, high, numThreads);
  std::function<void(int)> body = [&](int tid) {
    int start, end;
    get_chunk(low, high, numThreads, tid, start, end);
    for (int i = start; i < end; i++) lambda(i);
  };
  run_parallel(numThreads, body);
}

// 2-D parallel for: runs lambda(i, j) for i in [low1, high1) and j in [low2, high2). The outer (i) loop is split across threads.
void parallel_for(int low1, int high1, int low2, int high2,
                  std::function<void(int, int)> &&lambda, int numThreads) {
  check_args(low1, high1, numThreads);
  check_args(low2, high2, numThreads);
  std::function<void(int)> body = [&](int tid) {
    int start, end;
    get_chunk(low1, high1, numThreads, tid, start, end);
    for (int i = start; i < end; i++)
      for (int j = low2; j < high2; j++) lambda(i, j);
  };
  run_parallel(numThreads, body);
}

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


