CC=gcc
CFLAGS = -I. -I../../lab3/src
LAB3_SRC = ../../lab3/src/
LDFLAGS = -lpthread

parallel_min_max :  $(LAB3_SRC)utils.c  $(LAB3_SRC)find_min_max.c  $(LAB3_SRC)parallel_min_max.c
	$(CC) -o min_max_timeout $(LAB3_SRC)utils.c  $(LAB3_SRC)find_min_max.c  $(LAB3_SRC)parallel_min_max.c $(CFLAGS) 

process_memory : process_memory.c
	$(CC) -o show_memory process_memory.c $(CFLAGS) 

parallel_sum : parallel_sum.c sum_lib.c $(LAB3_SRC)/utils.c sum_lib.h
	$(CC) $(CFLAGS) -o $@ parallel_sum.c sum_lib.c $(LAB3_SRC)/utils.c $(LDFLAGS)

all : parallel_min_max process_memory

clean :
	rm min_max_timeout show_memory parallel_sum
