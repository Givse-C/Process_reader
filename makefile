CC       = gcc
CFLAGS  ?= -Wall -Wextra -O2
TARGET   = process_reader

all: $(TARGET)

$(TARGET): process_reader.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(TARGET)

.PHONY: all clean
