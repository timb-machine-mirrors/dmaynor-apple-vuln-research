# Path from 8.3 to 9: Firmware Execution

A 9/10 Black Hat talk requires a working exploit, not just DoS.

The gap: padded firmware upload → code execution on MT7932 chip → DMA proof.

## What's needed
1. Padded 8192B firmware passes CreateMapping (IOKit descriptor threshold solved)
2. Firmware format accepted by btmtk_load_rom_patch_connac3
3. Beacon payload writes 0xDEADBEEF to chip RAM 0x00901000
4. Read back via PCIe BAR confirms code execution
5. DMA to host physical memory via DART bypass SID 16/18

## Current status
- Steps 1-2 are the immediate test (one DEXT crash budget remaining)
- Steps 3-5 depend on step 2 succeeding
- If step 2 fails: analyze new crash site, adjust firmware, try again after reboot
