#
# Students' Makefile for the Malloc Lab
#


CC = gcc
CFLAGS = -Wall -O2 -m32 -Wno-unused-result -I./tests/driver -I.

OBJS = tests/driver/mdriver.o mm.o tests/driver/memlib.o tests/driver/fsecs.o tests/driver/fcyc.o tests/driver/clock.o tests/driver/ftimer.o

mdriver: $(OBJS)
	$(CC) $(CFLAGS) -o mdriver $(OBJS)

tests/driver/mdriver.o: tests/driver/mdriver.c tests/driver/fsecs.h tests/driver/fcyc.h tests/driver/clock.h tests/driver/memlib.h tests/driver/config.h mm.h
tests/driver/memlib.o: tests/driver/memlib.c tests/driver/memlib.h
mm.o: mm.c mm.h tests/driver/memlib.h
tests/driver/fsecs.o: tests/driver/fsecs.c tests/driver/fsecs.h tests/driver/config.h
tests/driver/fcyc.o: tests/driver/fcyc.c tests/driver/fcyc.h
tests/driver/ftimer.o: tests/driver/ftimer.c tests/driver/ftimer.h tests/driver/config.h
tests/driver/clock.o: tests/driver/clock.c tests/driver/clock.h

clean:
	rm -f *~ *.o mdriver tests/driver/*.o


