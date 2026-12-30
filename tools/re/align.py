"""Lays a function of one game beside its match in another (kin.py), instruction by instruction. That finds what kin.py
can't: a place inside a function, a global few functions use. And it shows what changed: a structure's size, a field's place.

    python tools/re/align.py halo4 groundhog 122def 1102910   # where these are: a place in the code, or data (with votes)
    python tools/re/align.py halo4 groundhog --changed 16d694 # the numbers that differ in it (address or name)
    python tools/re/align.py halo4 groundhog --changed-all    # ... each change (from -> to) in the whole game, by how often
"""
import difflib, re, sys
from collections import Counter

from capstone import x86

from game import rip
from kin import Kin

NUMBER = re.compile(r"-?0x[0-9a-f]+|(?<![\w])\d+")


class Align:
    def __init__(self, a, b):
        self.kin = Kin(a, b)
        self.a, self.b = self.kin.a, self.kin.b
        self.kept = {}

    def _read(self, game, at):
        f = game.functions[at]
        return list(game.dis(f.at, f.end))

    @staticmethod
    def _shape(i):
        """What an instruction is, whatever its numbers; registers' names count."""
        if i.mnemonic == "call" or i.mnemonic[0] == "j": return i.mnemonic
        return i.mnemonic + " " + NUMBER.sub("#", i.op_str)

    def pairs(self, at):
        """[(instruction of a, instruction of b)] for the function at `at` in a."""
        if at not in self.kept:
            to = self.kin.pairs.get(at)
            if to is None: return []
            x, y = self._read(self.a, at), self._read(self.b, to)
            m = difflib.SequenceMatcher(None, [self._shape(i) for i in x], [self._shape(i) for i in y], autojunk=False)
            self.kept[at] = [(x[p + k], y[q + k]) for p, q, n in m.get_matching_blocks() for k in range(n)]
        return self.kept[at]

    def code(self, at):
        f = self.a.function(at)
        for x, y in self.pairs(f.at) if f else ():
            if x.address == at: return y.address

    def data(self, at):
        votes = Counter()
        for f, _ in self.a.users.get(at, ()):
            for x, y in self.pairs(f if isinstance(f, int) else f.at):
                if rip(x) == at and rip(y) is not None: votes[rip(y)] += 1
        return votes.most_common(3)

    def changed(self, at):
        """(instruction of a, of b, [(from, to)]) where numbers differ, but for addresses and the stack's."""
        for x, y in self.pairs(at):
            if x.mnemonic == "call" or x.mnemonic[0] == "j" or rip(x) is not None: continue
            if any(o.type == x86.X86_OP_MEM and o.mem.base in (x86.X86_REG_RSP, x86.X86_REG_RBP) for o in x.operands): continue
            if "rsp" in x.op_str or "rbp" in x.op_str: continue
            p, q = NUMBER.findall(x.op_str), NUMBER.findall(y.op_str)
            if p != q: yield x, y, [(u, v) for u, v in zip(p, q) if u != v]


def main():
    al = Align(sys.argv[1], sys.argv[2])
    rest = sys.argv[3:]
    if "--changed-all" in rest:
        seen, where = Counter(), {}
        for f in al.kin.pairs:
            if al.kin.alike(f, al.kin.pairs[f]) < .8: continue
            for x, _, c in al.changed(f):
                for k in set(c): seen[k] += 1; where.setdefault(k, x.address)
        for (u, v), n in seen.most_common(80): print(f"{u:>10} -> {v:<10} {n:5}  first {where[u, v]:x}")
        return
    named = {n: a for a, n in al.a.names.items()}
    only = "--changed" in rest
    for w in rest:
        if w.startswith("--"): continue
        at = named[w] if w in named else int(w, 16)
        if only:
            f = al.a.function(at).at
            print(f"{f:x} -> {al.kin.pairs.get(f, 0):x} {al.a.names.get(f, '')}")
            for x, y, _ in al.changed(f): print(f"  {x.address:x} {x.mnemonic} {x.op_str:44} {y.address:x} {y.op_str}")
        elif al.a.section(at) == ".text":
            to = al.code(at)
            print(f"{al.a.names.get(at, ''):34}{at:x} {'%x' % to if to else '-'}")
        else: print(f"{al.a.names.get(at, ''):34}{at:x} data " + "  ".join(f"{t:x} ({n})" for t, n in al.data(at)))


if __name__ == "__main__": main()
