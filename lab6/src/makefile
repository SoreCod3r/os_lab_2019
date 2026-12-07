CC = gcc
CPPFLAGS += -D_POSIX_C_SOURCE=200809L
CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror
CFLAGS += -pthread
LDLIBS += -pthread
PROGRAMS = client server
LIBRARY = liblab6.a

.PHONY: all clean
all: $(PROGRAMS)

$(PROGRAMS): %: %.o $(LIBRARY)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(LIBRARY): common.o
	$(AR) rcs $@ $^

client.o server.o common.o: common.h

clean:
	rm -f $(PROGRAMS) $(LIBRARY) client.o server.o common.o
