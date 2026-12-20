CC=clang
CFLAGS=-Wall -Wextra -g -pedantic -std=c11 -D_DARWIN_C_SOURCE
LIBS=-pthread

OBJS=parse_rescuers.o parse_emergency_types.o parse_env.o log.o queue.o scheduler.o

all: server client

%.o: %.c
	$(CC) -pthread -c $(CFLAGS) $< -o $@

server: main.o $(OBJS)
	$(CC) $(CFLAGS) -o server main.o $(OBJS) $(LIBS)

client: client.o parse_env.o queue.o log.o
	$(CC) $(CFLAGS) -o client client.o parse_env.o queue.o log.o $(LIBS)

run: server
	./server

test: tests
	./tests

tests: tests.o $(OBJS)
	$(CC) $(CFLAGS) -o tests tests.o $(OBJS) $(LIBS)

clean:
	rm -f server client tests *.o *.log
