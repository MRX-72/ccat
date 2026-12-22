# Sample makefile
CC ?= cc
CFLAGS = -O2 -Wall

.PHONY: all clean

all: app

app: main.o util.o
	$(CC) $(CFLAGS) -o $@ $^

main.o: main.c
	$(CC) $(CFLAGS) -c $<

clean:
	rm -f app *.o
