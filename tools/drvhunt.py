#!/usr/bin/env python3
"""Static scan for signed drivers that expose physical memory or other
dangerous primitives. Nothing is loaded or executed.

Usage:
    drvhunt.py <dir-or-file> [--blocklist path.xml] [--loldrivers drivers.csv]
"""
import argparse
import csv
import hashlib
import os
import re
import struct
import sys

SECTION_MAP = {"ZwOpenSection", "ZwMapViewOfSection"}
PHYS_MAP = {"MmMapIoSpace", "MmMapLockedPagesSpecifyCache", "MmMapIoSpaceEx"}
PHYS_RANGES = {"MmGetPhysicalMemoryRanges"}
PROCESS_OPS = {"ZwTerminateProcess", "ZwOpenProcess", "PsLookupProcessByProcessId"}
MSR = {"__readmsr", "__writemsr"}


def read_imports(path):
    data = open(path, "rb").read()
    if len(data) < 0x40 or data[:2] != b"MZ":
        return []
    e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    if data[e_lfanew:e_lfanew + 4] != b"PE\0\0":
        return []
    coff = e_lfanew + 4
    num_sections = struct.unpack_from("<H", data, coff + 2)[0]
    opt_size = struct.unpack_from("<H", data, coff + 16)[0]
    opt = coff + 20
    magic = struct.unpack_from("<H", data, opt)[0]
    if magic == 0x20B:
        dir_off = opt + 112
    elif magic == 0x10B:
        dir_off = opt + 96
    else:
        return []
    import_rva, import_size = struct.unpack_from("<II", data, dir_off + 8)
    if not import_rva:
        return []

    sections = []
    sec = opt + opt_size
    for i in range(num_sections):
        o = sec + i * 40
        va, raw_size, raw_ptr = struct.unpack_from("<I", data, o + 12)[0], struct.unpack_from("<I", data, o + 16)[0], struct.unpack_from("<I", data, o + 20)[0]
        sections.append((va, raw_size, raw_ptr))

    def rva_to_off(rva):
        for va, size, ptr in sections:
            if va <= rva < va + size:
                return ptr + (rva - va)
        return None

    off = rva_to_off(import_rva)
    if off is None:
        return []
    names = []
    while True:
        desc = data[off:off + 20]
        if len(desc) < 20 or desc == b"\0" * 20:
            break
        name_rva = struct.unpack_from("<I", desc, 12)[0]
        if name_rva:
            no = rva_to_off(name_rva)
            if no is not None:
                end = data.find(b"\0", no)
                names.append(data[no:end].decode("latin1", "replace"))
        oft, ft = struct.unpack_from("<II", desc, 0)
        thunk_rva = oft or ft
        thunk_off = rva_to_off(thunk_rva) if thunk_rva else None
        step = 8 if magic == 0x20B else 4
        guard = 0
        while thunk_off is not None and guard < 4096:
            guard += 1
            if magic == 0x20B:
                entry = struct.unpack_from("<Q", data, thunk_off)[0]
            else:
                entry = struct.unpack_from("<I", data, thunk_off)[0]
            if entry == 0:
                break
            high = 1 << (63 if magic == 0x20B else 31)
            if not (entry & high):
                fo = rva_to_off(entry & (high - 1))
                if fo is not None:
                    end = data.find(b"\0", fo + 2)
                    names.append(data[fo + 2:end].decode("latin1", "replace"))
            thunk_off += step
        off += 20
        if len(names) > 5000:
            break
    return names


def load_blocklist(path):
    hashes, names = set(), set()
    if not path or not os.path.exists(path):
        return hashes, names
    text = open(path, encoding="utf-8", errors="replace").read()
    for m in re.finditer(r'Hash="([0-9A-Fa-f]{32,64})"', text):
        hashes.add(m.group(1).upper())
    for m in re.finditer(r'FileName="([^"]+)"', text):
        names.add(m.group(1).lower())
    return hashes, names


def load_loldrivers(path):
    hashes = set()
    if not path or not os.path.exists(path):
        return hashes
    text = open(path, encoding="utf-8", errors="replace").read()
    for h in re.findall(r"\b[0-9a-fA-F]{64}\b", text):
        hashes.add(h.upper())
    return hashes


def classify(imports):
    flags = []
    imp = set(imports)
    if SECTION_MAP & imp:
        flags.append("section-map")
    if PHYS_MAP & imp:
        flags.append("mmmapio")
    if PHYS_RANGES & imp:
        flags.append("phys-ranges")
    if PROCESS_OPS & imp:
        flags.append("process")
    if MSR & imp:
        flags.append("msr")
    return flags


def scan(target, block_hashes, block_names, lol_hashes):
    files = []
    if os.path.isdir(target):
        for root, _, names in os.walk(target):
            for n in names:
                if n.lower().endswith(".sys"):
                    files.append(os.path.join(root, n))
    else:
        files.append(target)

    results = []
    for path in files:
        try:
            data = open(path, "rb").read()
        except OSError:
            continue
        digest = hashlib.sha256(data).hexdigest().upper()
        imports = read_imports(path)
        flags = classify(imports)
        if not flags:
            continue
        name = os.path.basename(path)
        blocked_ms = digest in block_hashes or name.lower() in block_names
        blocked_lol = digest in lol_hashes
        results.append({
            "path": path, "name": name, "sha256": digest, "flags": flags,
            "blocked_ms": blocked_ms, "blocked_lol": blocked_lol,
            "imports": imports,
        })
    return results


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("target")
    ap.add_argument("--blocklist", default=r"C:\Users\ytax\AppData\Local\Temp\siv\vdb\VulnerableDriverBlockList\DriverPolicy_Enforced.xml")
    ap.add_argument("--loldrivers", default=r"C:\Users\ytax\AppData\Local\Temp\siv\loldrivers.csv")
    args = ap.parse_args()

    block_hashes, block_names = load_blocklist(args.blocklist)
    lol_hashes = load_loldrivers(args.loldrivers)
    results = scan(args.target, block_hashes, block_names, lol_hashes)

    order = {"section-map": 0, "mmmapio": 1, "phys-ranges": 2, "process": 3, "msr": 4}
    results.sort(key=lambda r: (min(order.get(f, 9) for f in r["flags"]), r["blocked_ms"], r["blocked_lol"]))

    print(f"{len(results)} drivers with dangerous imports (blocklist {len(block_hashes)} hashes / {len(block_names)} names, lol {len(lol_hashes)} hashes)")
    print()
    for r in results:
        flags = ",".join(r["flags"])
        state = "MS" if r["blocked_ms"] else ("LOL" if r["blocked_lol"] else "clean")
        print(f"{state:5} {r['sha256'][:12]} {flags:28} {r['name']}")
        if "section-map" in r["flags"] and state == "clean":
            print(f"      {r['path']}")


if __name__ == "__main__":
    main()
