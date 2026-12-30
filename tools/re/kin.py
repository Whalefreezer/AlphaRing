"""Finds one game's functions and globals in another: Halo 3, ODST, Reach, Halo 4 and Halo 2 Anniversary multiplayer are
one engine grown five ways, so what's known about one says where to look in the next.

    python tools/re/kin.py halo3 reach              # match all; how many, and how the pairs both games name came out
    python tools/re/kin.py halo3 reach f66ac b414c  # where these are (name or address), and how sure
    python tools/re/kin.py halo3 reach --named      # every named Halo 3 address

    python tools/re/kin.py halo3 reach --slots      # which part of the game state is which (all, or those given)
    python tools/re/kin.py halo3 reach --number 2f8 1408   # what a size or a field's place has become

It starts from pairs only one text or rare number fits, then walks the call graph: two matched functions call, and are
called by, matching ones, in the same order. The last column is how much alike the two are (1: same instructions), then
how many matched neighbours agree. A guess to read, not a fact: look at both (game.py) before using one.
Kept in build/re/<a>-<b>.kin.
"""
import difflib, os, pickle, sys, zlib
from collections import Counter, defaultdict

import numpy as np

from game import Game, ROOT, name_of

DIM = 512


class Kin:
    def __init__(self, a, b):
        self.a, self.b = Game(a), Game(b)
        self.pairs, self.votes = {}, {}
        kept = os.path.join(ROOT, "build", "re", f"{self.a.name}-{self.b.name}.kin")
        stamp = [self.a.pe.FILE_HEADER.TimeDateStamp, self.b.pe.FILE_HEADER.TimeDateStamp, os.path.getmtime(__file__)]
        self.va, self.vb = self._vectors(self.a), self._vectors(self.b)
        if os.path.exists(kept):
            s, pairs, votes = pickle.load(open(kept, "rb"))
            if s == stamp: self.pairs, self.votes = pairs, votes
        if not self.pairs:
            self._match()
            pickle.dump((stamp, self.pairs, self.votes), open(kept, "wb"))
        self.back = {g: f for f, g in self.pairs.items()}

    @staticmethod
    def _vectors(game):
        """How often each run of three instructions comes, square-rooted, length one."""
        out = {}
        for at, f in game.functions.items():
            v = np.zeros(DIM, "f4")
            ops = ["^"] + f.ops + ["$"]
            for i in range(len(ops) - 2): v[zlib.crc32(" ".join(ops[i:i + 3]).encode()) % DIM] += 1
            for x in f.imms: v[zlib.crc32(b"%d" % x) % DIM] += 2
            v = np.sqrt(v)
            out[at] = v / (np.linalg.norm(v) or 1)
        return out

    def alike(self, f, g):
        n, m = len(self.a.functions[f].ops), len(self.b.functions[g].ops)
        return float(self.va[f] @ self.vb[g]) * (min(n, m) / max(n, m)) ** .5

    def _pair(self, f, g, votes=0):
        if f in self.pairs or g in self.taken: return False
        self.pairs[f] = g; self.taken.add(g); self.votes[f] = votes; self.new.append((f, g))
        return True

    def _match(self):
        self.taken, self.new = set(), []
        for feature in (lambda f: [("s", s) for s in f.strings],
                        lambda f: [("i", x) for x in f.imms if 0x1000 < x < 0xFFFF0000 and x & (x - 1)],
                        lambda f: [("o", tuple(f.ops))] if len(f.ops) > 25 else []):
            for least in (.75, .45):
                where = []
                for game in (self.a, self.b):
                    w = defaultdict(set)
                    for at, f in game.functions.items():
                        for x in feature(f): w[x].add(at)
                    where.append(w)
                votes = Counter()
                for x, fs in where[0].items():
                    gs = where[1].get(x, ())
                    if len(fs) <= 3 and 0 < len(gs) <= 3:
                        for f in fs:
                            for g in gs: votes[f, g] += 1 / (len(fs) * len(gs))
                self._best({p: (self.alike(*p) + .1 * min(n, 4), n) for p, n in votes.items()}, least)
        for around in range(40):
            before = len(self.pairs)
            self._spread(.8 if around < 6 else .62 if around < 14 else .45)
            if around > 16 and len(self.pairs) - before < 5: break

    def _best(self, scores, least, margin=.04):
        """Takes pairs that are good enough and clearly the best for both."""
        rows, columns = defaultdict(list), defaultdict(list)
        for (f, g), (s, n) in scores.items(): rows[f].append((s, g)); columns[g].append((s, f))
        for (f, g), (s, n) in sorted(scores.items(), key=lambda x: -x[1][0]):
            if s < least: break
            if any(o != g and o not in self.taken and t > s - margin for t, o in rows[f]): continue
            if any(o != f and o not in self.pairs and t > s - margin for t, o in columns[g]): continue
            self._pair(f, g, n)

    def _spread(self, least):
        votes = Counter()
        for f, g in self.pairs.items():
            for fs, gs in (([t for _, t in self.a.functions[f].calls], [t for _, t in self.b.functions[g].calls]),):
                for x, y in self._between(fs, gs): votes[x, y] += 1
            fs = {u for u, w in self.a.users[f] if u not in self.pairs}
            gs = {u for u, w in self.b.users[g] if u not in self.taken}
            if len(fs) <= 12 and len(gs) <= 12:
                for x in fs:
                    for y in gs: votes[x, y] += .5
        scores = {}
        for (x, y), n in votes.items():
            if x in self.pairs or y in self.taken: continue
            scores[x, y] = (self.alike(x, y) + .06 * min(n, 6), n)
        self._best(scores, least)

    def _between(self, fs, gs):
        """Unmatched callees between the same matched ones, in order."""
        at = {}
        for j, y in enumerate(gs): at.setdefault(y, []).append(j)
        i0 = j0 = -1
        gaps = []
        for i, x in enumerate(fs):
            if x in self.pairs:
                later = [j for j in at.get(self.pairs[x], ()) if j > j0]
                if later: gaps.append((fs[i0 + 1:i], gs[j0 + 1:later[0]])); i0, j0 = i, later[0]
        gaps.append((fs[i0 + 1:], gs[j0 + 1:]))
        for p, q in gaps:
            p = [x for x in p if x in self.a.functions and x not in self.pairs]
            q = [y for y in q if y in self.b.functions and y not in self.taken]
            if len(p) * len(q) > 400: continue
            for i, x in enumerate(p):
                for j, y in enumerate(q):
                    if len(p) == len(q) and i != j and len(p) < 4: continue
                    yield x, y

    def data(self, address):
        """A global: what matched functions that use it use in its place, in the same order."""
        votes = Counter()
        for f, w in self.a.users[address]:
            if f not in self.pairs: continue
            p = [t for _, t in self.a.functions[f].refs]
            q = [t for _, t in self.b.functions[self.pairs[f]].refs]
            if len(p) == len(q):
                for x, y in zip(p, q):
                    if x == address: votes[y] += 1
            elif q:
                i = p.index(address) if address in p else 0
                votes[q[min(round(i * len(q) / len(p)), len(q) - 1)]] += .3
        return votes.most_common(3)

    def slots(self):
        """slot -> Counter of the other game's slots, from matched functions that take as many of them."""
        votes = defaultdict(Counter)
        for f, g in self.pairs.items():
            p, q = self.a.functions[f].slots, self.b.functions[g].slots
            if p and len(p) == len(q):
                for x, y in zip(p, q): votes[x][y] += 1 / len(p)
        return votes

    def numbers(self, wanted):
        """number -> Counter of what stands in its place, where matched functions run the same instructions."""
        votes = defaultdict(Counter)
        for f, g in self.pairs.items():
            fa = self.a.functions[f]
            if not wanted & (set(fa.imms) | set(fa.disps)) or self.alike(f, g) < .5: continue
            p, q = list(self.a.dis(fa.at, fa.end)), list(self.b.dis(g, self.b.functions[g].end))
            same = difflib.SequenceMatcher(None, [i.mnemonic for i in p], [i.mnemonic for i in q], autojunk=False)
            for i, j, n in same.get_matching_blocks():
                for x, y in zip(p[i:i + n], q[j:j + n]) if n > 2 else ():
                    if len(x.operands) != len(y.operands): continue
                    for u, v in zip(x.operands, y.operands):
                        if u.type != v.type: continue
                        if u.type == 2 and u.imm in wanted: votes[u.imm][v.imm] += 1
                        if u.type == 3 and u.mem.disp in wanted: votes[u.mem.disp][v.mem.disp] += 1
        return votes

    def find(self, what):
        by_name = {n: at for at, n in self.a.names.items()}
        at = by_name.get(what) or int(what, 16)
        name = self.a.names.get(at, "")
        f = self.a.function(at) if self.a.section(at) == ".text" else None
        if not f:
            return f"{name:32} {at:8x} data  " + "  ".join(f"{y:x} ({n:g})" for y, n in self.data(at))
        inside = "" if f.at == at else f" (inside {f.at:x})"
        g = self.pairs.get(f.at)
        if g is None: return f"{name:32} {at:8x}{inside} -"
        known = self.b.names.get(g, "")
        return f"{name:32} {at:8x}{inside} {g:8x}  {self.alike(f.at, g):.2f} {self.votes[f.at]:g} {known}"


if __name__ == "__main__":
    if len(sys.argv) < 3: sys.exit(__doc__)
    k, rest = Kin(sys.argv[1], sys.argv[2]), sys.argv[3:]
    if rest and rest[0] in ("--slots", "--number"):
        wanted = {int(x, 16) for x in rest[1:]}
        votes = k.slots() if rest[0] == "--slots" else k.numbers(wanted)
        for x in sorted(votes):
            if wanted and x not in wanted: continue
            print(f"  {x:5x} -> " + "  ".join(f"{y:x} ({n:.3g})" for y, n in votes[x].most_common(4)))
        sys.exit()
    if rest == ["--named"]: rest = [f"{a:x}" for a in sorted(k.a.names)]
    if rest:
        for r in rest: print(k.find(r))
        sys.exit()
    print(f"{k.a.name} -> {k.b.name}: {len(k.pairs)} of {len(k.a.functions)} functions matched")
    theirs = {n: at for at, n in k.b.names.items()}
    good = bad = none = 0
    for at, n in sorted(k.a.names.items()):
        if n not in theirs or k.a.section(at) != ".text": continue
        f = k.a.function(at)
        g = k.pairs.get(f.at)
        t = k.b.function(theirs[n])
        result = "not found" if g is None else "right" if g == t.at else f"WRONG {g:x}"
        good += result == "right"; none += g is None; bad += result[0] == "W"
        print(f"  {n:34} {at:x} -> {theirs[n]:x} {result}")
    print(f"named in both: {good} right, {bad} wrong, {none} not found")
