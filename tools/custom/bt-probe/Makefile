CC = clang
CFLAGS = -Wall -Wextra -O2 -arch arm64
FRAMEWORKS = -framework IOKit -framework CoreFoundation

all: bt_probe

bt_probe: bt_probe.c
	$(CC) $(CFLAGS) -o $@ $< $(FRAMEWORKS)

clean:
	rm -f bt_probe

.PHONY: all clean
