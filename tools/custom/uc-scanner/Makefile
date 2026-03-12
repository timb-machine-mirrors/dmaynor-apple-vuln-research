CC = clang
CFLAGS = -Wall -Wextra -O2 -arch arm64
FRAMEWORKS = -framework IOKit -framework CoreFoundation
TARGETS = uc_scanner uc_fuzz ks_scalar_probe iosurface_probe iosurface_stress aks_timing_probe iosurface_burst iosurface_propinject aks_struct_probe

all: $(TARGETS)

uc_scanner: uc_scanner.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -o $@ $<

uc_fuzz: uc_fuzz.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -o $@ $<

ks_scalar_probe: ks_scalar_probe.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -o $@ $<

iosurface_probe: iosurface_probe.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -framework IOSurface -o $@ $<

iosurface_stress: iosurface_stress.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -framework IOSurface -o $@ $<

aks_timing_probe: aks_timing_probe.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -o $@ $<

iosurface_burst: iosurface_burst.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -framework IOSurface -o $@ $<

iosurface_propinject: iosurface_propinject.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -framework IOSurface -o $@ $<

aks_struct_probe: aks_struct_probe.c
	$(CC) $(CFLAGS) $(FRAMEWORKS) -o $@ $<

clean:
	rm -f $(TARGETS)

.PHONY: all clean
