CC = gcc
CFLAGS = -std=c11 -O0 -Wall -Wextra -Werror
LDLIBS = -pthread
PROGRAMS = mutex_no_lock mutex_with_lock parallel_factorial deadlock
.PHONY: all clean
all: $(PROGRAMS)
mutex_no_lock: mutex.c
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)
mutex_with_lock: mutex.c
	$(CC) $(CFLAGS) -DUSE_MUTEX $< -o $@ $(LDLIBS)
parallel_factorial: parallel_factorial.c
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)
deadlock: deadlock.c
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)
clean:
	rm -f $(PROGRAMS)
