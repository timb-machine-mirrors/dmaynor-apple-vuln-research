KEXT_NAME = KernelProbe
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
    -Wall -Werror -Wno-deprecated-declarations -Wno-sign-conversion -O2

LDFLAGS = -arch $(ARCH) \
    -isysroot $(SDK) \
    -mkernel \
    -nostdlib \
    -Xlinker -kext \
    -Xlinker -export_dynamic

SOURCES = KernelProbe.c
OBJECTS = $(SOURCES:.c=.o)

.PHONY: all clean install uninstall load unload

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
	chown -R root:wheel $(KEXT_BUNDLE) 2>/dev/null || true

clean:
	rm -rf $(OBJECTS) $(KEXT_NAME) $(KEXT_BUNDLE)

install: $(KEXT_BUNDLE)
	sudo cp -R $(KEXT_BUNDLE) /Library/Extensions/
	sudo chown -R root:wheel /Library/Extensions/$(KEXT_BUNDLE)
	sudo chmod -R 755 /Library/Extensions/$(KEXT_BUNDLE)
	sudo kextutil /Library/Extensions/$(KEXT_BUNDLE)

uninstall:
	sudo kextunload /Library/Extensions/$(KEXT_BUNDLE) 2>/dev/null || true
	sudo rm -rf /Library/Extensions/$(KEXT_BUNDLE)

load: $(KEXT_BUNDLE)
	sudo chown -R root:wheel $(KEXT_BUNDLE)
	sudo kextutil $(KEXT_BUNDLE)

unload:
	sudo kextunload -b com.research.KernelProbe
