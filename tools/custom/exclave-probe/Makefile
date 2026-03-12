CC = clang
CFLAGS = -Wall -Wextra -O2 -arch arm64
LDFLAGS = -lSystem
TARGETS = exclave_probe

all: $(TARGETS)

exclave_probe: exclave_probe.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

clean:
	rm -f $(TARGETS)

.PHONY: all clean
