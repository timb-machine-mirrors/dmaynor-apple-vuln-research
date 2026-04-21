KEXT_NAME = JPEGObserver
KEXT_BUNDLE = $(KEXT_NAME).kext
SDK = $(shell xcrun --sdk macosx --show-sdk-path)
ARCH = arm64e

CC = xcrun -sdk macosx clang
CFLAGS = -arch $(ARCH) \
    -isysroot $(SDK) \
    -mkernel \
    -nostdlib \
    -DKERNEL \
    -DKERNEL_PRIVATE \
    -DDRIVER_PRIVATE \
    -DAPPLE \
    -DNeXT \
    -I$(SDK)/System/Library/Frameworks/Kernel.framework/Headers \
    -I$(SDK)/System/Library/Frameworks/IOKit.framework/Headers \
    -Wall -Wno-deprecated-declarations -Wno-sign-conversion -O2

LDFLAGS = -arch $(ARCH) \
    -isysroot $(SDK) \
    -mkernel \
    -nostdlib \
    -Xlinker -kext \
    -Xlinker -export_dynamic

SOURCES = JPEGObserver.c
OBJECTS = $(SOURCES:.c=.o)

.PHONY: all clean load unload reload

all: $(KEXT_BUNDLE)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(KEXT_NAME): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^

$(KEXT_BUNDLE): $(KEXT_NAME) Info.plist
	rm -rf $(KEXT_BUNDLE)
	mkdir -p $(KEXT_BUNDLE)/Contents/MacOS
	cp $(KEXT_NAME) $(KEXT_BUNDLE)/Contents/MacOS/
	cp Info.plist $(KEXT_BUNDLE)/Contents/
	chmod -R 755 $(KEXT_BUNDLE)

clean:
	rm -rf $(OBJECTS) $(KEXT_NAME) $(KEXT_BUNDLE)

load: $(KEXT_BUNDLE)
	sudo chown -R root:wheel $(KEXT_BUNDLE)
	sudo kextutil $(KEXT_BUNDLE)

unload:
	sudo kextunload $(KEXT_BUNDLE) 2>/dev/null || true

reload: unload load
