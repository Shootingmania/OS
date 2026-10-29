CC = gcc
CFLAGS = -Wall -Wextra -g -m32
TEST_FLAGS = -m32 -nostdlib -nostartfiles -fno-pie -Wl,-Ttext-segment=0x10000000

all: loader sum fib

loader: loader.c
	$(CC) $(CFLAGS) loader.c -o loader

sum: sum.c
	$(CC) $(TEST_FLAGS) sum.c -o sum

fib: fib.c
	$(CC) $(TEST_FLAGS) fib.c -o fib

clean:
	rm -f loader sum fib *.o

.PHONY: all clean