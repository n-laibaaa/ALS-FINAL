CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -g -O0
OBJS    = lexer.o parser.o semantic.o tac.o optimize.o codegen.o main.o

als: $(OBJS)
	$(CC) $(CFLAGS) -o als $(OBJS)

%.o: %.c als.h
	$(CC) $(CFLAGS) -c $<

# runs every tests/*.als with and without optimisation on the AVM simulator
test: als
	./tests/run_tests.sh

clean:
	rm -f *.o als

.PHONY: clean test
