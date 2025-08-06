CC = gcc
CFLAGS = -std=c99 -Wall -Iinclude
LDFLAGS =
SRC = $(wildcard src/*.c)
OBJ = $(SRC:.c=.o)
BIN = hexed

HAS_NCURSES := $(shell pkg-config --exists ncurses && echo 1)
HAS_PCRE := $(shell pkg-config --exists libpcre && echo 1)

ifeq ($(HAS_NCURSES),1)
CFLAGS += -DHAVE_NCURSES $(shell pkg-config --cflags ncurses)
LDFLAGS += $(shell pkg-config --libs ncurses)
endif

ifeq ($(HAS_PCRE),1)
CFLAGS += -DHAVE_PCRE $(shell pkg-config --cflags libpcre)
LDFLAGS += $(shell pkg-config --libs libpcre)
endif

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(BIN)