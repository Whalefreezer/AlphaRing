"""One game's code, taken apart once and kept (build/re/<game>.pkl): what every tool here works on.

    python tools/re/game.py reach            # stats
    python tools/re/game.py reach 26c204     # a function, with names, strings and thread-local slots written beside it
    python tools/re/game.py reach -x 26c204  # who refers to an address
    python tools/re/game.py reach -s "text"  # strings with that in them, and who uses them

Games: halo1 halo2 halo3 halo3odst haloreach halo4 groundhog (Halo 2 Anniversary multiplayer), or a start of one.
Needs pefile, capstone, numpy.
"""
import bisect, os, pickle, re, sys
from collections import defaultdict

import capstone
import pefile
from capstone import x86

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "offsets"))
from common import DEFAULT_MCC, ROOT, version

MCC = os.environ.get("MCC_DIR") or DEFAULT_MCC
GAMES = ["halo1", "halo2", "halo3", "halo3odst", "haloreach", "halo4", "groundhog"]
SHORT = {"reach": "haloreach", "odst": "halo3odst", "ce": "halo1", "h2a": "groundhog"}
VERSION = 3


class Function:
    """at, end; ops: mnemonics; calls: (where, target) in order; refs: (where, address) of data; imms: numbers of
    interest; slots: offsets read right off the thread's game state; strings."""
    __slots__ = ("at", "end", "ops", "calls", "refs", "imms", "disps", "slots", "strings")


def name_of(short):
    if short in SHORT: return SHORT[short]
    if short in GAMES: return short
    found = [g for g in GAMES if g.startswith(short)]
    if not found: sys.exit(f"no game {short}: {' '.join(GAMES)}")
    return found[0]


def rip(i):
    for o in i.operands:
        if o.type == x86.X86_OP_MEM and o.mem.base == x86.X86_REG_RIP: return i.address + i.size + o.mem.disp


class Game:
    def __init__(self, name):
        self.name = name_of(name)
        self.path = os.path.join(MCC, self.name, self.name + ".dll")
        if not os.path.exists(self.path): sys.exit(f"{self.name} isn't installed: no {self.path}")
        self.pe = pefile.PE(self.path, fast_load=True)
        self.image = bytes(self.pe.get_memory_mapped_image())
        self.sections = [(s.Name.rstrip(b"\0").decode(), s.VirtualAddress, s.VirtualAddress + s.Misc_VirtualSize)
                         for s in self.pe.sections]
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
        self.md.detail = True
        self.names = self._names()
        kept = os.path.join(ROOT, "build", "re", self.name + ".pkl")
        stamp = (VERSION, os.path.getsize(self.path), self.pe.FILE_HEADER.TimeDateStamp)
        if os.path.exists(kept):
            with open(kept, "rb") as f:
                if pickle.load(f) == stamp: self.functions, self.tls_index = pickle.load(f)
                else: self._analyse()
        else: self._analyse()
        if not os.path.exists(kept) or self.fresh:
            os.makedirs(os.path.dirname(kept), exist_ok=True)
            with open(kept, "wb") as f: pickle.dump(stamp, f); pickle.dump((self.functions, self.tls_index), f)
        self.starts = sorted(self.functions)
        self._users = None

    fresh = False

    def _names(self):
        """address -> name, from the project's own offset header."""
        header = os.path.join(ROOT, "lib/game/inc", version(), f"offset_{self.name}.h")
        names = {}
        if os.path.exists(header):
            for n, v in re.findall(r"(?:DefOffset\(\s*|#define )OFFSET_[A-Z0-9]+?_(\w+)[ ,]\s*(0x[0-9A-Fa-f]+)", open(header).read()):
                if int(v, 16) > 0x1000: names[int(v, 16)] = n
        return names

    def section(self, at):
        for n, a, b in self.sections:
            if a <= at < b: return n

    def string(self, at):
        if self.section(at) != ".rdata": return None
        end = self.image.find(b"\0", at, at + 200)
        text = self.image[at:end] if end > 0 else b""
        return text.decode() if len(text) >= 4 and all(32 <= c < 127 for c in text) else None

    def dis(self, a, b): return self.md.disasm(self.image[a:b], a)

    def function(self, at):
        """The function `at` is in."""
        i = bisect.bisect_right(self.starts, at) - 1
        f = self.functions[self.starts[i]]
        return f if f.at <= at < f.end else None

    def _analyse(self):
        self.fresh = True
        self.pe.parse_data_directories([pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXCEPTION"]])
        spans = sorted({(e.struct.BeginAddress, e.struct.EndAddress) for e in self.pe.DIRECTORY_ENTRY_EXCEPTION})
        starts = {a for a, _ in spans}
        text = next((a, b) for n, a, b in self.sections if n == ".text")
        # leaf functions have no unwind entry: whatever is called in between
        called = set()
        self.functions, tls = {}, defaultdict(int)
        todo = list(spans)
        ends = sorted(starts) + [text[1]]
        while todo:
            again = []
            for a, b in todo:
                if a in self.functions: continue
                f = self._function(a, b, tls)
                self.functions[a] = f
                for _, t in f.calls:
                    if text[0] <= t < text[1] and t not in starts and t not in called:
                        called.add(t)
                        end = ends[bisect.bisect_right(ends, t)]
                        i = bisect.bisect_right(spans, (t, 1 << 40)) - 1
                        if i >= 0 and spans[i][0] < t < spans[i][1]: continue
                        again.append((t, self._leaf_end(t, min(end, t + 0x4000))))
            todo = again
        self.tls_index = max(tls, key=tls.get)
        for f in self.functions.values(): f.slots = self._slots(f)

    def _leaf_end(self, a, limit):
        furthest = a
        for i in self.dis(a, limit):
            if i.mnemonic[0] == "j" and i.operands and i.operands[0].type == x86.X86_OP_IMM and i.mnemonic != "jmp":
                furthest = max(furthest, i.operands[0].imm)
            if i.mnemonic in ("ret", "jmp", "int3") and i.address >= furthest: return i.address + i.size
        return limit

    def _function(self, a, b, tls):
        f = Function()
        f.at, f.end, f.ops, f.calls, f.refs, f.imms, f.disps, f.strings, f.slots = a, b, [], [], [], [], [], [], []
        last_rip = None
        for i in self.dis(a, b):
            f.ops.append(i.mnemonic)
            t = rip(i)
            if t is not None:
                f.refs.append((i.address, t))
                s = self.string(t) if i.mnemonic == "lea" else None
                if s: f.strings.append(s)
                if i.mnemonic == "mov": last_rip = t
            for o in i.operands:
                if o.type == x86.X86_OP_IMM:
                    if i.mnemonic in ("call", "jmp"):
                        if i.mnemonic == "call" or not a <= o.imm < b: f.calls.append((i.address, o.imm))
                    elif i.mnemonic[0] != "j" and (o.imm > 0x40 or o.imm < -0x40): f.imms.append(o.imm & 0xFFFFFFFF)
                elif o.type == x86.X86_OP_MEM:
                    if o.mem.segment == x86.X86_REG_GS and last_rip: tls[last_rip] += 1
                    elif o.mem.base not in (x86.X86_REG_RIP, x86.X86_REG_RSP, x86.X86_REG_RBP, 0) and abs(o.mem.disp) > 0x40:
                        f.disps.append(o.mem.disp)
        return f

    def _slots(self, f):
        """The parts of the thread's game state it takes: `mov r, [state + slot]`, the slot often a register's number."""
        if not any(t == self.tls_index for _, t in f.refs): return []
        number, state, found = {}, set(), []
        index = set()
        for i in self.dis(f.at, f.end):
            ops = i.operands
            if i.mnemonic == "mov" and len(ops) == 2 and ops[0].type == x86.X86_OP_REG:
                r, o = self._wide(i, ops[0].reg), ops[1]
                if o.type == x86.X86_OP_IMM:
                    number[r] = o.imm; state.discard(r); index.discard(r); continue
                if o.type == x86.X86_OP_REG:
                    s = self._wide(i, o.reg)
                    (state.add if s in state else state.discard)(r)
                    if s in number: number[r] = number[s]
                    else: number.pop(r, None)
                    continue
                if o.type == x86.X86_OP_MEM:
                    m = o.mem
                    base, idx = self._wide(i, m.base) if m.base else None, self._wide(i, m.index) if m.index else None
                    if m.base == x86.X86_REG_RIP and rip(i) == self.tls_index: index.add(r); number.pop(r, None); state.discard(r); continue
                    if m.segment != x86.X86_REG_GS and m.scale == 8 and idx in index:
                        state.add(r); number.pop(r, None); index.discard(r); continue
                    slot = None
                    if base in state: slot = m.disp + (number.get(idx, None) or 0 if idx else 0) if not idx or idx in number else None
                    elif idx in state and m.scale == 1 and base in number: slot = m.disp + number[base]
                    if slot is not None and i.op_str.split(",")[1].strip().startswith("qword"): found.append(slot)
                    state.discard(r); number.pop(r, None); index.discard(r); continue
            elif i.mnemonic == "lea" and len(ops) == 2 and ops[1].type == x86.X86_OP_MEM:
                m, r = ops[1].mem, self._wide(i, ops[0].reg)
                base = self._wide(i, m.base) if m.base and m.base != x86.X86_REG_RIP else None
                if base in number and not m.index: number[r] = number[base] + m.disp
                else: number.pop(r, None)
                state.discard(r); index.discard(r)
            elif i.mnemonic == "xor" and ops[0].type == x86.X86_OP_REG and i.op_str.split(", ")[0] == i.op_str.split(", ")[1]:
                r = self._wide(i, ops[0].reg); number[r] = 0; state.discard(r); index.discard(r)
            elif i.mnemonic == "call":
                for r in ("a", "c", "d", "8", "9", "10", "11"): number.pop(r, None); state.discard(r); index.discard(r)
            elif ops and ops[0].type == x86.X86_OP_REG and i.mnemonic not in ("cmp", "test", "push"):
                r = self._wide(i, ops[0].reg); number.pop(r, None); state.discard(r); index.discard(r)
        return found

    WIDE = {}

    def _wide(self, i, reg):
        """One name for rax, eax, ax and al."""
        if reg not in self.WIDE:
            n = i.reg_name(reg)
            m = re.fullmatch(r"r(\d+)[dwb]?", n)
            self.WIDE[reg] = m[1] if m else (re.sub(r"^[re]|[xlh]$", "", n) if n[-1] in "xlh" else re.sub(r"^r|^e|l$", "", n))
        return self.WIDE[reg]

    @property
    def users(self):
        """address -> [(function, where)]"""
        if self._users is None:
            self._users = defaultdict(list)
            for f in self.functions.values():
                for w, t in f.calls + f.refs: self._users[t].append((f.at, w))
        return self._users

    def label(self, at):
        if at in self.names: return self.names[at]
        s = self.string(at)
        return repr(s) if s else None

    def show(self, a, b):
        print(f"--- {a:x}-{b:x} {self.names.get(a, '')}")
        for i in self.dis(a, b):
            t = rip(i)
            if t is None and i.mnemonic == "call" and i.operands[0].type == x86.X86_OP_IMM: t = i.operands[0].imm
            note = self.label(t) if t is not None else None
            note = f"  ; {t:x}" + (f" {note}" if note else "") if t is not None and (note or i.mnemonic != "call") else ""
            print(f"{i.address:x} {i.mnemonic} {i.op_str}{note}")


def main():
    if len(sys.argv) < 2: sys.exit(__doc__)
    g, rest = Game(sys.argv[1]), sys.argv[2:]
    if not rest:
        print(f"{g.name}: {len(g.functions)} functions, thread-local index at {g.tls_index:x}, "
              f"{sum(bool(f.slots) for f in g.functions.values())} use the game state")
    elif rest[0] == "-x":
        for h in rest[1:]:
            print("==", h, g.label(int(h, 16)) or "")
            for f, w in g.users[int(h, 16)]: print(f"  in {f:x} at {w:x} {g.names.get(f, '')}")
    elif rest[0] == "-s":
        for m in re.finditer(rb"[ -~]*" + re.escape(rest[1].encode()) + rb"[ -~]*\0", g.image):
            u = g.users[m.start()]
            print(f"{m.start():x} {m[0][:-1].decode()!r}: " + " ".join(f"{f:x}" for f, _ in u))
    else:
        for h in rest:
            if "-" in h: g.show(*(int(y, 16) for y in h.split("-")))
            else:
                f = g.function(int(h, 16))
                g.show(f.at, f.end) if f else print(h, "is in no function")


if __name__ == "__main__":
    import game  # so that what is kept is game.Function whoever asks
    game.main()
