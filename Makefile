CC = gcc
CFLAGS = -Wall -Wextra -pthread -g

SRC = server.c room.c storage.c
HDR = room.h storage.h
OBJ = $(SRC:.c=.o)

.PHONY: all asan tsan clean

all: server

server: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

%.o: %.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<

asan: server-asan
tsan: server-tsan

server-asan: $(SRC) $(HDR)
	$(CC) $(CFLAGS) -fsanitize=address -o $@ $(SRC)

server-tsan: $(SRC) $(HDR)
	$(CC) $(CFLAGS) -fsanitize=thread -o $@ $(SRC)

clean:
	rm -f server server-asan server-tsan $(OBJ)
	rm -rf server-asan.dSYM server-tsan.dSYM
