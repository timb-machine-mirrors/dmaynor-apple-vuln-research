CC = clang
CFLAGS = -Wall -Wextra -O2 -arch arm64
FRAMEWORKS = -framework IOKit -framework CoreFoundation
TARGETS = uc_scanner uc_fuzz

all: $(TARGETS)

uc_scanner: uc_scanner.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -o $@ $<

uc_fuzz: uc_fuzz.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -o $@ $<

clean:
	rm -f $(TARGETS)

.PHONY: all clean
