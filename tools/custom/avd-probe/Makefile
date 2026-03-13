CC = clang
CFLAGS = -Wall -Wextra -O2 -arch arm64
FRAMEWORKS = -framework VideoToolbox -framework CoreMedia -framework CoreVideo \
             -framework CoreFoundation -framework Foundation

all: avd_nal_probe

avd_nal_probe: avd_nal_probe.m
	$(CC) $(CFLAGS) $(FRAMEWORKS) -o $@ $<

clean:
	rm -f avd_nal_probe

.PHONY: all clean
