#!/usr/bin/env python3
"""Fine-grained (per-epoch) first-mover flow for seed-1, all 5120 epochs."""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

OUT = os.path.join(os.path.dirname(__file__), "figures")
rows = [l.split() for l in open(os.path.join(os.path.dirname(__file__), "flow_seed1_full.txt"))][1:]
ep  = [int(r[0]) for r in rows]
a2b = [int(r[2]) for r in rows]
b2a = [int(r[3]) for r in rows]
cop = [int(r[4]) for r in rows]
top = [a + b for a, b in zip(a2b, b2a)]

def panel(ax, lo, hi, title):
    m = [i for i in range(len(ep)) if lo <= ep[i] <= hi]
    x = [ep[i] for i in m]
    ax.fill_between(x, 0, [a2b[i] for i in m], color="#1f77b4", alpha=0.85, label="A→B")
    ax.fill_between(x, [a2b[i] for i in m], [top[i] for i in m], color="#d62728", alpha=0.85, label="B→A")
    ax.set_xlabel("epoch"); ax.set_ylabel("territory bytes / epoch")
    ax2 = ax.twinx()
    ax2.plot(x, [cop[i] for i in m], color="black", lw=1.2, label="copy ops (reads/writes)")
    ax2.set_ylabel("copy ops / epoch")
    ax.set_title(title)
    h1, l1 = ax.get_legend_handles_labels(); h2, l2 = ax2.get_legend_handles_labels()
    ax.legend(h1 + h2, l1 + l2, loc="upper left", fontsize=8)

# full run
fig, ax = plt.subplots(figsize=(10, 5))
panel(ax, 1, 5120, "Per-epoch first-mover flow, full run (seed-1, bff_noheads 131,072)\n"
                   "two-wave takeover: partial sweep ~4480, fixation ~5060–5120")
fig.tight_layout(); fig.savefig(f"{OUT}/fig6_firstmover_full.png", dpi=140); plt.close(fig)

# zoom on the transition
fig, ax = plt.subplots(figsize=(10, 5))
panel(ax, 4400, 5120, "Zoom: the emergence transition at single-epoch resolution\n"
                      "Wave 1 (~4480) decays; Wave 2 (~5060) fixates (A→B ratio → 1300×)")
fig.tight_layout(); fig.savefig(f"{OUT}/fig7_firstmover_zoom.png", dpi=140); plt.close(fig)

# log view of both directions, full run
fig, ax = plt.subplots(figsize=(10, 4.5))
ax.semilogy(ep, a2b, color="#1f77b4", lw=1, label="A→B")
ax.semilogy(ep, b2a, color="#d62728", lw=1, label="B→A")
ax.set_xlabel("epoch"); ax.set_ylabel("territory bytes / epoch (log)")
ax.set_title("Per-epoch A→B vs B→A (log): first-mover gap widens, two waves at the end")
ax.legend(); ax.grid(alpha=0.3, which="both")
fig.tight_layout(); fig.savefig(f"{OUT}/fig8_firstmover_full_log.png", dpi=140); plt.close(fig)
print("wrote fig6_firstmover_full.png, fig7_firstmover_zoom.png, fig8_firstmover_full_log.png")
