#!/usr/bin/env python3
"""Demonstrate pre/post state per interaction, using pairs-log + consecutive checkpoints.

checkpoint .dat format: reset_index:u64, num_programs:u64, epoch:u64, then soup bytes
  (num_programs * 64).  File <E>.dat = soup state AFTER epoch E ran.
So for epoch E: pre = file <E-1>.dat, post = file <E>.dat.
"""
import sys, struct, os, argparse
from read_pairs import read_pairs

TAPE = 64
# BFF command glyphs for readability; other bytes shown as '.'
CMD = {ord(c): c for c in "[]+-.,<>{}"}

def load_soup(path):
    with open(path, "rb") as f:
        _ri, nprog, _ep = struct.unpack("<3Q", f.read(24))
        soup = f.read(nprog * TAPE)
    return nprog, soup

def prog(soup, i):
    return soup[i*TAPE:(i+1)*TAPE]

def render(b):
    return "".join(CMD.get(x, "·") for x in b)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pairs"); ap.add_argument("ckptdir")
    ap.add_argument("--epoch", type=int, default=10)
    args = ap.parse_args()

    # collect pairs for the requested epoch
    pairs_for = None
    it = read_pairs(args.pairs)
    next(it)  # header
    for kind, epoch, pairs in it:
        if epoch == args.epoch:
            pairs_for = pairs; break
    assert pairs_for is not None, f"epoch {args.epoch} not in pairs log"

    pre_f  = os.path.join(args.ckptdir, f"{args.epoch-1:010d}.dat")
    post_f = os.path.join(args.ckptdir, f"{args.epoch:010d}.dat")
    _, pre  = load_soup(pre_f)
    _, post = load_soup(post_f)

    print(f"epoch {args.epoch}: {len(pairs_for)} pairs.  pre={os.path.basename(pre_f)} post={os.path.basename(post_f)}")
    # find a pair whose programs changed (an actual interaction effect)
    shown = 0
    for a, b in pairs_for:
        pa0, pb0 = prog(pre, a),  prog(pre, b)
        pa1, pb1 = prog(post, a), prog(post, b)
        if (pa0, pb0) != (pa1, pb1):
            print(f"\n--- pair (slot {a}) <-> (slot {b}) ---")
            print(f"  pre  A: {render(pa0)}")
            print(f"  post A: {render(pa1)}   {'[changed]' if pa0!=pa1 else ''}")
            print(f"  pre  B: {render(pb0)}")
            print(f"  post B: {render(pb1)}   {'[changed]' if pb0!=pb1 else ''}")
            shown += 1
            if shown >= 3:
                break
    if shown == 0:
        print("  (no pair changed this epoch — try another --epoch)")

if __name__ == "__main__":
    main()
