# kernel-memory-lab

Reading another process's memory on Windows 11 with HVCI enabled, through a
signed driver. I built it to understand how virtual to physical translation
works when you can't just call `ReadProcessMemory`.

Two pieces: a client that loads `DirectIo64.sys` and maps physical memory, and
a page-table walker on top of it. The walker gets the system CR3 out of the low
1 MB, then the target's CR3 from its `EPROCESS`, and resolves any virtual
address from there.

Everything runs against a mock process that prints the address of its state
struct, so there's a known value at a known address to check against. No game
and no anti-cheat involved.

## How it works

1. Load the driver under a random service name. The device name follows it.
2. Read the low 1 MB. `PROCESSOR_START_BLOCK` holds the system CR3 at `+0xA0`.
3. Handle table -> target `EPROCESS` -> `DirectoryTableBase` at `+0x28`.
4. Walk PML4 / PDPT / PD / PT. 1 GB and 2 MB pages handled.
5. PEB -> module list -> base and size. Read and scan from there.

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

`tbmap` prints the system CR3 and the physical address of `ntoskrnl`. It's the
fastest way to check translation on a new machine.

Output from a working run on 25H2:

```
attached pid=24532 cr3=466b29000 peb=19bc6e0000
module base=7ff6e4f70000 size=2b000
scan=1 hit=7ff6e4f70000 base_match=1
state read=1 magic=47414d45 health=100
```

## Status

Reads, translation and scan work. Writes aren't wired up: the write IOCTL is
gated and needs the driver's own bit-clear to open it, and that's a kernel code
patch I'm not doing outside a VM. 5-level paging isn't handled.

## Notes

- `MmMapIoSpace` can't map page-table pages past Windows 10 1803. That's why
  most "physical R/W" drivers are useless for translation.
- The system CR3 offsets are from MemProcFS. `+0x70` holds the kernel entry,
  `+0xA0` the CR3.
- The superfetch VA-to-PA trick doesn't hold up on 25H2. Wrote up what happened
  in [byovd-research](https://github.com/yTax/byovd-research).
- Writing to kernel memory without understanding it costs a bugcheck. Two,
  actually.
