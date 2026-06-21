#!/usr/bin/env python3
"""Read & verify a cubff pairs-log (provenance of 'what got paired with what').

File format:
  header:  b"CUBFFPRS" + uint64 num_programs + uint64 seed + uint64 mutation_prob
  per epoch: uint64 epoch + uint64 num_pairs + num_pairs*(uint32 a, uint32 b)
"""
import sys, struct, argparse

def read_pairs(path, max_epochs=None):
    with open(path, "rb") as f:
        magic = f.read(8)
        assert magic == b"CUBFFPRS", f"bad magic {magic!r}"
        num_programs, seed, mut = struct.unpack("<3Q", f.read(24))
        yield ("header", num_programs, seed, mut)
        n = 0
        while True:
            hdr = f.read(16)
            if len(hdr) < 16:
                break
            epoch, num_pairs = struct.unpack("<2Q", hdr)
            buf = f.read(num_pairs * 8)
            pairs = struct.unpack(f"<{num_pairs*2}I", buf)
            pairs = list(zip(pairs[0::2], pairs[1::2]))
            yield ("epoch", epoch, pairs)
            n += 1
            if max_epochs and n >= max_epochs:
                break

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("path")
    ap.add_argument("--show", type=int, default=5, help="show first N pairs of first/last epoch")
    args = ap.parse_args()
    it = read_pairs(args.path)
    _, num_programs, seed, mut = next(it)
    print(f"num_programs={num_programs}  seed={seed}  mutation_prob={mut} (/2^30 = {mut/2**30:.3e})")
    first = None; last = None; total_epochs = 0
    bad = 0
    for kind, epoch, pairs in it:
        total_epochs += 1
        if first is None:
            first = (epoch, pairs)
        last = (epoch, pairs)
        # verify disjointness: every slot appears at most once among the paired slots
        flat = [x for p in pairs for x in p]
        if len(set(flat)) != len(flat):
            bad += 1
    print(f"epochs_logged={total_epochs}  first_epoch={first[0]}  last_epoch={last[0]}")
    print(f"pairs/epoch (first)={len(first[1])}  disjointness_violations={bad}")
    e0, p0 = first
    print(f"\nepoch {e0}: first {args.show} pairs (slot_a, slot_b):")
    for a, b in p0[:args.show]:
        print(f"   {a:>7} <-> {b:>7}")
    eL, pL = last
    print(f"epoch {eL}: first {args.show} pairs:")
    for a, b in pL[:args.show]:
        print(f"   {a:>7} <-> {b:>7}")

if __name__ == "__main__":
    main()
