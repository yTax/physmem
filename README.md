# physmem

Physical memory access and VA-to-PA translation on Windows 11, through a signed
driver. Reads, page-table walk, module discovery, pattern scan.

Tested on Windows 11 25H2 (26200) with HVCI enabled.

## Requirements

- Windows 11 x64
- `DirectIo64.sys` (PassMark) — not included, put it next to the binaries
- Visual Studio 2022 and CMake 3.25+

## Build

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

## Usage

Elevated shell, driver image and `mock_game.exe` next to the binaries:

```
tbmap.exe --image C:\path\DirectIo64.sys --cr3
tbengine.exe --image C:\path\DirectIo64.sys --writes
```

`tbmap` prints the system CR3 and the physical page of `ntoskrnl`. Use it to
check translation on a new machine.

`tbengine` starts the mock, attaches, resolves the module, scans it and reads
the mock's state struct:

```
attached pid=24532 cr3=466b29000 peb=19bc6e0000
module base=7ff6e4f70000 size=2b000
scan=1 hit=7ff6e4f70000 base_match=1
state read=1 magic=47414d45 health=100
```

## Test rig

`mock_game.exe` is the target for every run. It allocates a `GameState` struct
on a private page, writes the address and its PID to `mock_state.txt` next to
the executable (`"%p %lu"`), then loops updating a tick counter.

`tbengine.exe` reads that file, attaches to the PID, resolves `mock_game.exe`
in the module list, scans its first bytes, reads the state struct and checks
`magic == 0x47414d45`.

No real target or anti-cheat is involved. The point is a known value at a
known address to verify translation against.

## API

```cpp
tb::DirectIo io;
io.Load(image_path);                    // service + device, random name
io.Read(pa, buffer, size);              // physical read, section-mapped

tb::Paging paging(&io, cr3);
paging.Translate(va, pa);               // 4-level walk
paging.Read(va, buffer, size);

tb::Engine engine;
engine.Attach(L"mock_game.exe", image_path);
engine.Module(L"mock_game.exe", module);
engine.Read(va, value);
engine.Scan(module, pattern, mask, hit);
```

## Layout

```
include/tb/directio.h   driver client: map / unmap / read
include/tb/paging.h     page-table walk
include/tb/engine.h     process attach, module, read, scan
src/                    implementations
tools/tbmap.cpp         CR3 probe
tools/tbengine.cpp      full test against the mock
tests/mock_game.cpp     target process with a known state page
```

## Status

| | |
|---|---|
| physical read | works |
| VA-to-PA translation | works, 4-level |
| module discovery | works |
| pattern scan | works |
| writes | works (one-bit gate patch, verified by signature) |
| 5-level paging | not handled |

Writes go through the same driver. The write IOCTL is gated by an MD5 tag and a
PCI vendor check; `EnableWrites()` checks the gate bytes (`40 38 71 2C` at RVA
`0x35FE`) and clears one bit at `0x3601` through the driver's own bit-clear
IOCTL. If the bytes don't match, it refuses to patch.

The driver is loaded from a throwaway copy in `%TEMP%` and the copy is deleted
after the device opens. Patching the gate dirties the image's cached pages,
which makes CI reject the original path on a later load; the copy avoids that.

## Notes

- `MmMapIoSpace` cannot map page-table pages past Windows 10 1803. Drivers using
  it can read data pages only. This project uses `ZwMapViewOfSection` instead.
- System CR3 lives at `+0xA0` in `PROCESSOR_START_BLOCK` in the low 1 MB; the
  kernel entry is at `+0x70`. Offsets from MemProcFS.
- Reads of unmapped physical pages return zeros, not errors. Validate content.


