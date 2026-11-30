# kernel-memory-lab

A small research project around one question: on Windows 11 with memory
integrity (HVCI) turned on, how far can a normal userland process get at
another process's memory using nothing but a signed driver?

Turns out: all the way, if you pick the right driver and walk the page tables
yourself.

This is a lab, not a product. Everything is tested against a mock process I
wrote for it, so there is no game, no anti-cheat and no target involved.

## What it does

1. loads a signed driver under a random service name and opens the device it
   creates
2. reads the first megabyte of physical memory and pulls the system CR3 out of
   the boot stub Windows leaves there
3. finds the target process's `EPROCESS` through the handle table and reads
   its `DirectoryTableBase` (`+0x28`)
4. walks the page tables, so any virtual address resolves to an exact physical
   page
5. resolves loaded modules from the PEB, scans their memory, reads fields

```
userland                                 kernel
────────                                 ──────
tbengine                                  DirectIo64.sys
   │  IOCTL: map page  ───────────────▶   \Device\PhysicalMemory
   │                                          │
   ├─ read low 1 MB ──▶ system CR3            │
   ├─ handle table ──▶ EPROCESS ──▶ process CR3
   ├─ page-table walk ──▶ any VA -> PA
   └─ read page ◀─────────────────────────────┘
```
The mock "game" prints the address of its state struct. The engine reads it,
matches its magic, and that's the whole loop.

```
system cr3=1ae000
nt=fffff80586200000 pa=11c000000 mz=5a4d
process cr3=321208000
module base=7ff654e60000 size=2b000
state read=1 magic=47414d45 health=100
```

## Why this driver

`DirectIo64.sys` maps `\Device\PhysicalMemory` with `ZwMapViewOfSection`.
Most drivers that advertise physical memory access use `MmMapIoSpace`, and the
kernel refuses to apply that to page-table pages on modern Windows - so those
drivers can read data pages, but not the tables that say where data lives.

That one difference is the whole project.

## Layout

```
include/tb/directio.h   driver client: map / unmap / read
include/tb/paging.h     page-table walk over the physical reader
include/tb/engine.h     attach, module, read, scan
src/                    implementations
tools/tbmap.cpp         CR3 probe: low stub -> ntoskrnl
tools/tbengine.cpp      full run against the mock
tests/mock_game.cpp     target process with a known state page
```

## Build

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

## Run

Elevated, with the driver image and `mock_game.exe` next to the binaries:

```
build\Release\tbmap.exe --image C:\path\DirectIo64.sys --cr3
build\Release\tbengine.exe --image C:\path\DirectIo64.sys
```

`tbmap` prints the system CR3 and the physical address of `ntoskrnl`, which is
the quickest way to check that translation works on a given machine.

## Status

| | |
|---|---|
| read / translate / scan | done, verified |
| writes | not wired; the write IOCTL is gated and needs the driver's own bit-clear to open up |
| 5-level paging | not handled |

## Notes

- `MmMapIoSpace` cannot map page-table pages past Windows 10 1803. This is the
  reason the usual "physical R/W" drivers are useless for translation.
- The system CR3 lives at `+0xA0` in the `PROCESSOR_START_BLOCK` in the low
  1 MB. Credit to MemProcFS for the offsets.
- The superfetch VA-to-PA trick is a dead end on 25H2: image pages are missing
  from the map and stale entries shadow real ones. Details in [byovd-research](https://github.com/yTax/byovd-research).
- Writing to kernel memory you don't understand costs a bugcheck. Learned
  twice.

