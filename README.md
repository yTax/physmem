# titan-bypass

Kernel read/write backend for the Titan external. One signed driver, no
service left in the SCM, no file left on disk, no kernel code of ours.

Status: load + physical R/W verified against the mock target on Windows 11
25H2 (26200) with HVCI running. Module discovery through the PEB is not
reliable yet, see Known issues.

## Layout

```
include/tb/driver.h    driver bootstrap and physical I/O
include/tb/phys.h      VA -> PA translation and memory access
include/tb/proc.h      process lookup, PEB, module walk
include/tb/hygiene.h   post-load verification
src/                   implementations
tools/tbcli.cpp        operator front end (load / read / write)
tests/mock_game.cpp    target process with a known state page
tests/tbmock.cpp       end-to-end run against the mock
scripts/embed.py       turns the driver image into an obfuscated blob
```

## How it works

1. **Load.** The driver image is embedded obfuscated at build time
   (`-DTB_DRIVER_IMAGE=...`, the `.sys` is never committed). At runtime it is
   decrypted, written to a random name under `%TEMP%`, registered under a
   random service name, started, and the service key and file are removed as
   soon as the device answers. The image name in the module list is therefore
   random and the file no longer exists.
2. **Translate.** `SystemSuperfetchInformation` class 6 returns one entry per
   PFN; each entry reports a virtual address currently mapped at that PFN.
   Scanning the ranges from class 17 builds a resident VA -> PA map in about
   0.5 s (~1.7M entries, ~27 MB). No CR3, no page-table reads, no per-build
   offsets.
3. **Access.** Reads and writes go straight to physical memory through the
   driver: 4 KB per IOCTL, ~1 µs per call. Nothing opens the game process for
   `PROCESS_VM_READ`, so ObRegisterCallbacks has nothing to strip.

The loader never unloads the driver. It lives until reboot, which is also what
keeps `MmUnloadedDrivers` empty.

## Safety rules

- No writes into kernel structures other than the driver's own I/O. An earlier
  revision renamed driver/device objects through physical writes and faulted
  the unload handler (`0x7E`); that path is gone and must not come back
  without a VM to test it in.
- No wildcard service operations. Ever. Only the exact service name this
  process created.
- The driver is never stopped by the loader.

## Build

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
      -DTB_DRIVER_IMAGE="C:\path\to\ALSysIO64.sys"
cmake --build build --config Release
```

Without `TB_DRIVER_IMAGE` the library builds against an empty image so the
tests compile, but `Load()` returns `ImageMissing`.

## Run the mock test

Elevated, `mock_game.exe` and `tbmock.exe` side by side:

```
tbmock.exe            # loads, maps, reads and writes the mock state
tbmock.exe --keep     # development: keeps the service key so sc stop works
```

## Known issues

- **Module walk returns nothing.** The PFN map stores one VA per physical page;
  when a page is mapped in more than one address space the reported VA is
  arbitrary, so a lookup can land on a stale mapping. Reads that can be
  validated by content (the mock state page, checked against its magic) are
  reliable; pointer chasing from the PEB is not. Fix direction: validate each
  translated page (MZ + PE header) before trusting it, or take the module
  range from the caller and scan it page by page with validation.
- The device object keeps the name the driver shipped with. Renaming it in
  memory is the path that crashed the box; it stays out until it can be tested
  in a VM.
