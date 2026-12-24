CC ?= gcc
CFLAGS ?= -std=c17 -Wall -Wextra -Wpedantic -Werror
lab1: lab1.c
	$(CC) $(CFLAGS) $< -o $@
.PHONY: clean
clean:
	rm -f lab1
