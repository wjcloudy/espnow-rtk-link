from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from sustain import passes, search


def sample(ok):
    return {"sent": 2000, "received": 1999 if ok else 1998, "goodput": "960.0kbps"}


assert passes(sample(True)) and not passes(sample(False))
assert not passes(dict(sent=0, received=0))
assert not passes(dict(sent=2, received=3))
calls = []


def run(seconds, cap, phase):
    calls.append((seconds, cap, phase))
    return sample(cap == "auto" and len(calls) == 1 or isinstance(cap, int) and cap <= 800)


rows = search(run, True)
assert len(rows) == 2 and all(passes(r) for r in rows)
assert calls[:2] == [(20, "auto", "confirm")] * 2
assert calls[-1] == calls[-2] and 600 <= calls[-1][1] <= 800
assert not search(lambda *_: sample(False), True)
assert len(search(lambda *_: sample(True), False)) == 1
print("Sustained rate search and strict threshold passed")
