CC = clang
CFLAGS = -Wall -Wextra -O2 -arch arm64
FRAMEWORKS = -framework IOKit -framework CoreFoundation
TARGET = uc_scanner

all: $(TARGET)

$(TARGET): uc_scanner.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -o $@ $<

clean:
	rm -f $(TARGET)

.PHONY: all clean
