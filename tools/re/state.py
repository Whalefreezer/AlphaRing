"""What a game's state is made of: the engine names each part as it allocates it, by thread-local slot.

    python tools/re/state.py reach            # slot, bytes (or elements x bytes), name
    python tools/re/state.py halo3 reach      # both, side by side by name

A part with something for each local player is a bank block (docs/EXTRA_PLAYERS.md): its size is about four (now and then
five) times something, and functions on it compute with a user's index (blocks.py).
"""
import sys

from capstone import x86

from game import Game, rip


def parts(game):
    """slot -> (name, size, count): count 0 for a plain block, else elements of an array."""
    found = {}
    for f in game.functions.values():
        if not f.strings or not any(t == game.tls_index for _, t in f.refs): continue
        number, name, made = {}, None, None
        for i in game.dis(f.at, f.end):
            ops = i.operands
            w = lambda r: game._wide(i, r)
            if i.mnemonic == "lea" and ops[1].mem.base == x86.X86_REG_RIP:
                s = game.string(rip(i))
                number.pop(w(ops[0].reg), None)
                if s and w(ops[0].reg) in ("d", "c"): name = s
            elif i.mnemonic == "lea" and ops[1].mem.base:
                b = w(ops[1].mem.base)
                if b in number and not ops[1].mem.index: number[w(ops[0].reg)] = number[b] + ops[1].mem.disp
                else: number.pop(w(ops[0].reg), None)
            elif i.mnemonic == "call":
                if name: made = (name, number.get("9"), number.get("8"), number.get("d")); name = None
                for r in ("a", "c", "d", "8", "9", "10", "11"): number.pop(r, None)
            elif i.mnemonic == "mov" and ops[0].type == x86.X86_OP_MEM and ops[1].type == x86.X86_OP_REG and made:
                m = ops[0].mem
                if m.base in (x86.X86_REG_RIP, x86.X86_REG_RSP, x86.X86_REG_RBP) or "qword" not in i.op_str: continue
                b, x = w(m.base), w(m.index) if m.index else None
                slot = number.get(b) if x and b in number else number.get(x) if x else m.disp if not m.index else None
                if slot is not None and 0 <= slot + (m.disp if x else 0) < 0x1000 and slot % 8 == 0:
                    slot += m.disp if x else 0
                    n, nine, eight, two = made
                    found.setdefault(slot, (n, nine, 0) if not eight else (n, eight, two or nine or 0))
                    made = None
            elif ops and ops[0].type == x86.X86_OP_REG:
                r = w(ops[0].reg)
                if i.mnemonic == "mov" and ops[1].type == x86.X86_OP_IMM: number[r] = ops[1].imm
                elif i.mnemonic == "mov" and ops[1].type == x86.X86_OP_REG and w(ops[1].reg) in number: number[r] = number[w(ops[1].reg)]
                elif i.mnemonic == "xor" and ops[1].type == x86.X86_OP_REG and w(ops[1].reg) == r: number[r] = 0
                elif i.mnemonic not in ("cmp", "test", "push"): number.pop(r, None)
    return found


def size(p):
    n, s, c = p
    return f"{c:x} x {s or 0:x}" if c else f"{s:x}" if s else "?"


if __name__ == "__main__":
    if len(sys.argv) < 2: sys.exit(__doc__)
    games = [Game(a) for a in sys.argv[1:]]
    tables = [parts(g) for g in games]
    if len(games) == 1:
        for slot, p in sorted(tables[0].items()): print(f"{slot:5x} {size(p):>14}  {p[0]}")
    else:
        by = [{p[0]: (slot, p) for slot, p in t.items()} for t in tables]
        for slot, p in sorted(tables[0].items()):
            print(f"{p[0][:44]:44} " + " | ".join(f"{b[p[0]][0]:5x} {size(b[p[0]][1]):>12}" if p[0] in b else " " * 18 for b in by))
        for n in sorted({n for b in by[1:] for n in b} - set(by[0])):
            print(f"{n[:44]:44} " + " | ".join(f"{b[n][0]:5x} {size(b[n][1]):>12}" if n in b else " " * 18 for b in by))
