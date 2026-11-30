# winphys-lab

Physical-memory lab: exact virtual-to-physical translation through a signed
driver, module discovery, and a mock target to test against.

Status: engine verified on Windows 11 25H2 (26200) with HVCI running. Reads,
module walk and scan are proven end to end against `mock_game.exe`. The
single-driver write path is designed but not implemented; writes currently go
through a second signed driver.

## Drivers

| driver | role | why |
|---|---|---|
| `DirectIo64.sys` (PassMark, `b147a26d…7841b4a`) | page tables + reads | maps `\Device\PhysicalMemory` with `ZwMapViewOfSection`, the only way to read page-table pages |
| `ALSysIO64.sys` (ALCPU, `119c48b7…39d280`) | writes | 4-byte physical writes; optional, only when a feature needs to write |

`DirectIo64` derives its device name from its service name (`\Device\%ws`), so a
random service gives a random device and no fixed name to find. Its read IOCTL
needs no authentication.

Single-driver mode is possible. The write IOCTL (`0x8011E044`, `Flag=1`) is
gated by an MD5 tag over a hard-coded key (`0xD2EA5CCDFC18499B`) plus a PCI
vendor check. The gate can be disabled with the driver's own unauthenticated
bit-clear IOCTL at RVA `0x3601`. Not implemented yet; it belongs in a VM first.

## Layout

```
include/tb/directio.h   DirectIo64 client (map / unmap / read)
include/tb/paging.h     CR3 walk over the physical reader
include/tb/engine.h     attach, module, read, write, scan
include/tb/driver.h     ALSysIO64 client (optional write backend)
src/                    implementations
tools/tbmap.cpp         CR3 probe: low stub -> ntoskrnl
tools/tbengine.cpp      full test against the mock
tools/tbcli.cpp         small manual front end
tests/mock_game.cpp     target process with a known state page
```

## How it works

1. load `DirectIo64.sys` under a random service name, open `\\.\<name>`
2. read the low 1 MB, pull the system CR3 out of the processor start block
3. handle table (`SystemExtendedHandleInformation`) gives the target `EPROCESS`
4. read `EPROCESS+0x28` for the process CR3
5. `PEB` -> `InMemoryOrderModuleList` -> module base and size
6. translate any VA with a 4-level walk, read the page through the driver
7. writes: translate, then 4-byte writes through the optional backend

## Verified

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

## Build

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

## Run

Elevated, with the drivers and `mock_game.exe` available:

```
build\Release\tbmap.exe --image C:\path\DirectIo64.sys --cr3
build\Release\tbengine.exe --image C:\path\DirectIo64.sys
```

## Limits

- 4-level paging only; LA57 not handled
- the PFN/superfetch path was tried and dropped: image pages are absent and
  lookups land on stale pages
- driver hashes are known; this is a lab, not a stealth build
