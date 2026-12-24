#!/usr/bin/env python3
"""Runs the stock jmcs library code in an ARM emulator, without and with src/native/iap2_fix.c.

iap2_scan_libraries_info and iap2_storage_detach are jmcs's own instructions; the functions they
call are replaced by small stand-ins. The patch is applied by the built libcp_p2.so itself.
Needs CLARITYLINK_JMCS (stock jmcs) and the Python package "unicorn"; prints SKIP without them.
"""
import os
import struct
import sys
from inspect import signature

HERE = os.path.dirname(os.path.abspath(__file__))
HOOK = os.path.join(HERE, "..", "src", "native", "build", "libcp_p2.so")
JMCS = os.environ.get("CLARITYLINK_JMCS", "")
if not os.path.isfile(JMCS):
    print("SKIP: set CLARITYLINK_JMCS to your head unit's stock jmcs binary to run this check")
    sys.exit(0)
try:
    from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_HOOK_INTR, UC_HOOK_MEM_INVALID, UC_MODE_THUMB, Uc, UcError
    from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1,
                                   UC_ARM_REG_R2, UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_R6,
                                   UC_ARM_REG_R7, UC_ARM_REG_R8, UC_ARM_REG_R9, UC_ARM_REG_R10,
                                   UC_ARM_REG_R11, UC_ARM_REG_SP)
except ImportError:
    print("SKIP: python package 'unicorn' not installed")
    sys.exit(0)

JMCS_BASE, HOOK_BASE = 0x40065000, 0x41000000
STUBS, HEAP, STACK_TOP, DONE = 0x50000000, 0x60000000, 0x70100000, 0x50FFFFF0
SC, DEVICE, INFO, IFC = HEAP + 0x1000, HEAP + 0x2000, HEAP + 0x3000, HEAP + 0x4000
R_ABS32, R_GLOB_DAT, R_JUMP_SLOT, R_RELATIVE = 2, 21, 22, 23
UWE_ALREADY, UWE_FAILED = 8, 22  # results seen in r8 in the saved crash records
LOCAL, RADIO = 0, 2
ARM_CACHEFLUSH = 0xF0002
PATCH_START, PATCH_END = 0xEA6B4, 0xEA72C
SAVED = [UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_R6, UC_ARM_REG_R7, UC_ARM_REG_R8,
         UC_ARM_REG_R9, UC_ARM_REG_R10, UC_ARM_REG_R11]


class Elf:
    """The parts of a 32-bit ARM ELF file needed to load it: segments, relocations, symbols."""

    def __init__(self, path):
        self.data = open(path, "rb").read()
        d = self.data
        phoff, shoff = struct.unpack_from("<II", d, 28)
        phentsize, phnum, shentsize, shnum = struct.unpack_from("<HHHH", d, 42)
        self.loads = []
        for i in range(phnum):
            kind, off, vaddr, _, filesz, memsz = struct.unpack_from("<6I", d, phoff + i * phentsize)
            if kind == 1:
                self.loads.append((off, vaddr, filesz, memsz))
        sections = [struct.unpack_from("<10I", d, shoff + i * shentsize) for i in range(shnum)]
        self.symbols, self.relocs = {}, []
        for s in sections:
            if s[1] in (2, 11):  # SYMTAB, DYNSYM
                for name, value, _ in self._syms(s, sections[s[6]]):
                    if value:
                        self.symbols.setdefault(name, value)
            elif s[1] == 9 and s[6]:  # REL, linked to its symbol table
                table = sections[s[6]]
                names = self._syms(table, sections[table[6]])
                for k in range(s[5] // 8):
                    where, info = struct.unpack_from("<II", d, s[4] + 8 * k)
                    self.relocs.append((where, info & 0xFF, names[info >> 8][0], names[info >> 8][1]))

    def _syms(self, table, strings):
        out = []
        for k in range(table[5] // 16):
            name, value, _, _, _, _ = struct.unpack_from("<IIIBBH", self.data, table[4] + 16 * k)
            end = self.data.index(b"\0", strings[4] + name)
            out.append((self.data[strings[4] + name:end].decode("latin1"), value, k))
        return out


JMCS_ELF, HOOK_ELF = Elf(JMCS), Elf(HOOK)


class Machine:
    def __init__(self, patched, libraries, fail_register=False):
        self.uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
        self.calls, self.logs, self.fault, self.flushed = [], [], None, None
        self.stub_at, self.handles = {}, 0x2007
        self.libraries, self.registered, self.fail_register = list(libraries), False, fail_register
        for base, size in ((STUBS, 0x1000000), (HEAP, 0x100000), (STACK_TOP - 0x100000, 0x101000)):
            self.uc.mem_map(base, size)
        self.load(JMCS_ELF, JMCS_BASE)
        self.load(HOOK_ELF, HOOK_BASE)
        self.uc.hook_add(UC_HOOK_CODE, self.on_code)
        self.uc.hook_add(UC_HOOK_MEM_INVALID, self.on_fault)
        self.uc.hook_add(UC_HOOK_INTR, self.on_syscall)
        for name, fn in self.jmcs_stubs().items():
            self.stub_at[JMCS_BASE + (JMCS_ELF.symbols[name] & ~1)] = (name, fn)
        self.build_state()
        if patched:
            log = self.stub("fix_log", lambda a: self.logs.append(self.cstr(a)) or 0)
            ok = self.call(HOOK_BASE + HOOK_ELF.symbols["cl_iap2_fix_install"], JMCS_BASE, log)
            assert ok == 1, f"patch refused: {self.logs}"
            assert self.flushed and self.flushed[0] <= PATCH_START and self.flushed[1] >= PATCH_END, \
                f"instruction cache not flushed over the patch: {self.flushed}"

    # --- loading -------------------------------------------------------------------------
    def load(self, elf, base):
        top = max(v + m for _, v, _, m in elf.loads)
        self.uc.mem_map(base, (top + 0xFFF) & ~0xFFF)
        for off, vaddr, filesz, _ in elf.loads:
            self.uc.mem_write(base + vaddr, elf.data[off:off + filesz])
        for where, kind, name, value in elf.relocs:
            old = self.word(base + where)
            if kind == R_RELATIVE:
                new = old + base
            elif kind in (R_GLOB_DAT, R_JUMP_SLOT, R_ABS32):
                new = base + value if value else self.stub(name, LIBC.get(name))
                new += old if kind == R_ABS32 and value else 0
            else:
                continue
            self.put(base + where, new)

    def stub(self, name, fn):
        for at, (known, _) in self.stub_at.items():
            if known == name and at >= STUBS:
                return at | 1
        at = STUBS + 0x100 * (1 + sum(a >= STUBS for a in self.stub_at))
        self.stub_at[at] = (name, fn)
        return at | 1

    # --- memory helpers ------------------------------------------------------------------
    def word(self, at):
        return struct.unpack("<I", self.uc.mem_read(at, 4))[0]

    def put(self, at, value):
        self.uc.mem_write(at, struct.pack("<I", value & 0xFFFFFFFF))

    def cstr(self, at):
        return bytes(self.uc.mem_read(at, 200)).split(b"\0")[0].decode("latin1")

    # --- execution -----------------------------------------------------------------------
    def on_code(self, uc, at, _size, _user):
        if at not in self.stub_at:
            return
        name, fn = self.stub_at[at]
        assert fn, f"unexpected call to {name}"
        args = [uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2)]
        result = fn(self, *args) if name in LIBC else fn(*args[:len(signature(fn).parameters)])
        uc.reg_write(UC_ARM_REG_R0, (result or 0) & 0xFFFFFFFF)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def on_syscall(self, uc, _number, _user):
        """The only system call here is the kernel's cache flush after patching."""
        assert uc.reg_read(UC_ARM_REG_R7) == ARM_CACHEFLUSH, "unexpected system call"
        self.flushed = (uc.reg_read(UC_ARM_REG_R0) - JMCS_BASE, uc.reg_read(UC_ARM_REG_R1) - JMCS_BASE)
        uc.reg_write(UC_ARM_REG_R0, 0)

    def on_fault(self, uc, _access, address, _size, _value, _user):
        self.fault = (uc.reg_read(UC_ARM_REG_PC) - JMCS_BASE, address)
        return False

    def call(self, at, *args):
        for reg, value in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2), args):
            self.uc.reg_write(reg, value)
        for i, reg in enumerate(SAVED):
            self.uc.reg_write(reg, 0xA0A0A000 + i)
        self.uc.reg_write(UC_ARM_REG_SP, STACK_TOP)
        self.uc.reg_write(UC_ARM_REG_LR, DONE | 1)
        try:
            self.uc.emu_start(at | 1, DONE, count=200000)
        except UcError:
            assert self.fault, "emulator error without a memory fault"
            return None
        assert self.uc.reg_read(UC_ARM_REG_PC) & ~1 == DONE, "did not return"
        assert self.uc.reg_read(UC_ARM_REG_SP) == STACK_TOP, "stack not balanced"
        for i, reg in enumerate(SAVED):
            assert self.uc.reg_read(reg) == 0xA0A0A000 + i, "callee-saved register changed"
        return self.uc.reg_read(UC_ARM_REG_R0)

    # --- the phone and jmcs around the code under test -------------------------------------
    def build_state(self):
        nothing = self.stub("callback", lambda: 0)
        for k in range(16):
            self.put(IFC + 4 * k, nothing)
        for offset in (0xAC, 0xB0, 0xBC):  # interface tables
            self.put(SC + offset, IFC)
        self.put(SC + 0x08, HEAP + 0x5000)  # worker, set by the attach callback
        self.put(SC + 0x30, 0x2007)         # phone handle, same
        self.put(SC + 0x80, HEAP + 0x5100)
        self.uc.mem_write(HEAP + 0x5100, b"serial\0")
        self.entries = []
        for k, kind in enumerate(self.libraries):
            at = HEAP + 0x6000 + 0x40 * k
            self.put(at, HEAP + 0x5200)
            self.put(at + 4, HEAP + 0x5200)
            self.uc.mem_write(at + 8, bytes([kind]))
            self.entries.append(at)

    def next_library(self, _ctx, previous):
        i = self.entries.index(previous) + 1 if previous else 0
        return self.entries[i] if i < len(self.entries) else 0

    def note(self, name, result=0):
        def fn():
            self.calls.append(name)
            return result
        return fn

    def alloc_device(self, _sc, out):
        self.handles += 1
        self.put(out, self.handles)
        return 0

    def register(self):
        self.calls.append("register")
        if self.fail_register:
            return UWE_FAILED
        if self.registered:
            return UWE_ALREADY
        self.registered = True
        self.put(SC + 0xA4, HEAP + 0x7000)
        return 0

    def jmcs_stubs(self):
        names = {
            "j_device_get_owner_ctx": lambda: SC,
            "iap2_media_lib_info_get_next": self.next_library,
            "iap2_media_lib_info_free": self.note("info_free"),
            "j_strdup_d": lambda text: text,
            "mc_dev_alloc": self.alloc_device,
            "mc_ios_dev_child_register": self.register,
            "mc_ios_dev_child_unregister": self.note("unregister"),
            "mc_dev_attach_ex": self.note("attached"),
            "mc_dev_detach": lambda handle: self.calls.append(f"dev_detach {handle:#x}"),
            "os_strlen": lambda: 6,
            "os_strncmp": lambda: 1,  # the serial number is not "undefined"
            "jmalloc_d": lambda: HEAP + 0x8000,
        }
        for quiet in ("je_get_file_name", "set_dev_serial_num", "mc_iap2_dev_attach", "os_snprintf",
                      "common_set_dev_uid", "jos_safe_leave_d", "jos_safe_enter_d", "os_log_print",
                      "cache_obj_create_dev_context", "cache_obj_create_dev_tables", "uwe_str",
                      "dbg_get_time_diff", "jfree_d", "mc_iap2_dev_detach", "os_delay_ms",
                      "cache_obj_delete_dev_context", "cm_common_uninit_db_task"):
            names[quiet] = lambda: 0
        return names

    def library_info(self):
        self.call(JMCS_BASE + JMCS_ELF.symbols["iap2_scan_libraries_info"], DEVICE, INFO)


def _memcmp(m, a, b, n):
    return 0 if m.uc.mem_read(a, n) == m.uc.mem_read(b, n) else 1


def _memcpy(m, a, b, n):
    m.uc.mem_write(a, bytes(m.uc.mem_read(b, n)))
    return a


LIBC = {"memcmp": _memcmp, "memcpy": _memcpy, "__aeabi_memcpy": _memcpy, "mprotect": lambda _m, _addr, _len, _prot: 0}


def check(name, condition, detail=""):
    if not condition:
        print(f"FAIL: {name} {detail}")
        sys.exit(1)
    print(f"ok: {name}")


def main():
    crash_pc = (JMCS_ELF.symbols["iap2_storage_detach"] & ~1) + 0x1C

    m = Machine(patched=False, libraries=[LOCAL])
    m.library_info()
    check("stock: one library attaches", m.fault is None and "attached" in m.calls, m.fault or m.calls)
    m.library_info()
    check("stock: a second library update crashes as on the car (0x20d1)",
          m.fault == (crash_pc, 0x20D1), m.fault)

    m = Machine(patched=True, libraries=[LOCAL])
    m.library_info()
    first = list(m.calls)
    check("fixed: one library attaches as before",
          m.fault is None and first == ["register", "attached", "info_free"], m.fault or first)
    m.library_info()
    check("fixed: a second library update is skipped, the first stays attached",
          m.fault is None and m.word(SC + 0x74) == 0x2008 and m.word(SC + 0xC8) == 0
          and m.calls == first + ["info_free"], m.fault or m.calls)
    check("fixed: the skip is logged", any("skipped" in line for line in m.logs), m.logs)

    m = Machine(patched=True, libraries=[RADIO, LOCAL, LOCAL, RADIO])
    m.library_info()
    check("fixed: two libraries in one message, radio entries still read",
          m.fault is None and m.calls == ["register", "attached", "info_free"]
          and m.word(SC + 0x84) != 0, m.fault or m.calls)

    m = Machine(patched=True, libraries=[LOCAL], fail_register=True)
    m.library_info()
    check("fixed: a real failure is cleaned up once, without a crash",
          m.fault is None and m.calls == ["register", "dev_detach 0x2008", "info_free"]
          and m.word(SC + 0x74) == 0, m.fault or m.calls)

    m = Machine(patched=False, libraries=[])
    at = JMCS_BASE + 0xEA6B4
    m.uc.mem_write(at, b"\0")
    log = m.stub("fix_log", lambda a: m.logs.append(m.cstr(a)) or 0)
    before = bytes(m.uc.mem_read(JMCS_BASE + 0xEA000, 0x1000))
    refused = m.call(HOOK_BASE + HOOK_ELF.symbols["cl_iap2_fix_install"], JMCS_BASE, log)
    check("other firmware: nothing is patched",
          refused == 0 and bytes(m.uc.mem_read(JMCS_BASE + 0xEA000, 0x1000)) == before, m.logs)
    print("PASS: music library crash reproduced in stock jmcs code and gone with the fix")


if __name__ == "__main__":
    main()
