# winphys-lab

Physical-memory read/write lab: CR3 translation and module discovery. One signed driver, no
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
   driver: 4 KB per IOCTL, ~1 Âµs per call. Nothing opens the game process for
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

- **The PFN map is not a reliable page table.** On 25H2 the per-PFN virtual
  address is meaningful for private pages but not for everything: image
  (section-backed) pages are missing from the map entirely, and a PEB lookup
  can land on another process's PEB. Measured on the mock: the state page
  resolves and validates against its magic every run; the target's PEB page
  resolves to a different process almost every run, and the image base VA has
  zero candidates. Reads validated by content are fine, pointer chasing is not.
- Consequence: module discovery cannot rely on this map. The product path is
  either CR3-based translation (needs a backend that can read page-table
  pages) or a fully validated scan for the PE header, with the module range
  supplied by the caller.
- The device object keeps the name the driver shipped with. Renaming it in
  memory is the path that crashed a test box (`0x7E` on unload); it stays out
  until it can be tested in a VM.

## DirectIO backend (page tables)

`tb::DirectIo` drives `DirectIo64.sys` (PassMark, SHA-256
`b147a26d...7841b4a`, dual-signed including Microsoft WHCP). It maps
`\Device\PhysicalMemory` with `ZwMapViewOfSection`, so unlike ALSysIO it can
read page-table pages.

- device name comes from the service name (`\Device\%ws`), so a random service
  gives a random device and no fixed name to find
- `0x8011E044` map one page: `{u64 section; u64 ios; u64 mdl; u32 size;
  u64 physical; u64 mapped_va; u8 writeable; u8 mac[16]}` (0x3D bytes)
- `0x8011E048` unmap, same request
- writes need the hard-coded MD5 tag and a vendor-ID check; reads do not

Verified end to end on 25H2 with HVCI running:

```
service=e6lf5rel
low1m nonzero bytes=263695
stub at 1000 jmp=100064de9 target=fffff805868a9560 cr3=1ae000
cr3=1ae000
ntoskrnl va=fffff80586200000
levels=4 pa=11c000000 mz=5a4d
```

That is the exact translation primitive: low-stub CR3, 4-level walk, kernel
base resolved to its physical page and the page starts with `MZ`.
### Full chain

`tbproc.exe` runs the whole thing against `mock_game.exe`:

```
system cr3=1ae000
nt=fffff80586200000 pa=11c000000 mz=5a4d
eprocess va=ffffb90a2cb680c0
process cr3=321208000
peb=41355ef000 image_base=7ff654e60000
module base=7ff654e60000 size=2b000 found=1
state read=1 magic=47414d45 health=100
state pa=348a74000 translated=1
write=1 health=1337
```

Exact translation end to end: low-stub CR3, EPROCESS -> process CR3, PEB ->
module list, state page -> physical address, write through the second backend,
read back through the page-table path. No superfetch involved.

