#!/usr/bin/env python3
"""First-mover flow for the seed-1 run: per-epoch A->B / B->A taint transfer + copy activity."""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

OUT = os.path.join(os.path.dirname(__file__), "figures")
rows = [l.split() for l in open(os.path.join(os.path.dirname(__file__), "flow_seed1.txt"))][1:]
ep   = [int(r[0]) for r in rows]
a2b  = [int(r[2]) for r in rows]
b2a  = [int(r[3]) for r in rows]
cop  = [int(r[4]) for r in rows]
EMERGE = 4481

fig, ax = plt.subplots(figsize=(9.5, 5.5))
# stacked area: total height = bytes of territory transferred; split shows direction
ax.fill_between(ep, 0, a2b, color="#1f77b4", alpha=0.85, label="A→B  (first mover → second)")
ax.fill_between(ep, a2b, [a+b for a, b in zip(a2b, b2a)], color="#d62728", alpha=0.85,
                label="B→A  (second mover → first)")
ax.set_xlabel("epoch")
ax.set_ylabel("bytes of territory transferred per epoch\n(taint readout, summed over 65,536 reactions)")
ax.axvline(EMERGE, color="gold", lw=2, ls="--")
ax.text(EMERGE, ax.get_ylim()[1]*0.97, " emergence", color="#8a6d00", va="top", fontsize=9)

# secondary axis: total copy operations (reads/writes) per epoch
ax2 = ax.twinx()
ax2.plot(ep, cop, color="black", lw=1.8, marker="o", ms=3, label="total copy ops (reads/writes)")
ax2.set_ylabel("total copy operations per epoch")

ax.set_title("First-mover advantage in the seed-1 run (bff_noheads, 131,072 programs)\n"
             "A→B dominates throughout (overall 6.1×), exploding at emergence")
h1, l1 = ax.get_legend_handles_labels()
h2, l2 = ax2.get_legend_handles_labels()
ax.legend(h1 + h2, l1 + l2, loc="upper left", fontsize=9)
fig.tight_layout(); fig.savefig(f"{OUT}/fig4_firstmover.png", dpi=140); plt.close(fig)

# companion: log-scale lines to expose the pre-emergence ratio growth
fig, ax = plt.subplots(figsize=(9.5, 4.5))
ax.semilogy(ep, a2b, "-o", color="#1f77b4", ms=3, label="A→B")
ax.semilogy(ep, b2a, "-s", color="#d62728", ms=3, label="B→A")
ax.axvline(EMERGE, color="gold", lw=2, ls="--"); ax.text(EMERGE, max(a2b), " emergence", color="#8a6d00", fontsize=9)
ax.set_xlabel("epoch"); ax.set_ylabel("bytes transferred / epoch (log)")
ax.set_title("Same data, log scale: A→B advantage grows 1.35×→3.8× before the sweep, then 15× spike")
ax.legend(loc="center left"); ax.grid(alpha=0.3, which="both")
fig.tight_layout(); fig.savefig(f"{OUT}/fig5_firstmover_log.png", dpi=140); plt.close(fig)
print("wrote fig4_firstmover.png and fig5_firstmover_log.png")
