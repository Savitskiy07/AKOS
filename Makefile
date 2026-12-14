CFLAGS = -std=c17 -O2 -Wall -Wextra -Wpedantic
all: server visitors observer
%: %.c net.h
	$(CC) $(CFLAGS) $< -o $@
test: all
	python3 test.py
clean:
	rm -f server visitors observer
.PHONY: all clean test
