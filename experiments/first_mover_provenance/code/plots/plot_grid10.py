#!/usr/bin/env python3
"""10 per-epoch A->B vs B->A log plots (one per seed) + a 2x5 grid."""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

HERE = os.path.dirname(__file__)
OUT = os.path.join(HERE, "figures")
os.makedirs(os.path.join(OUT, "seeds"), exist_ok=True)

def load(s):
    r = [l.split() for l in open(os.path.join(HERE, f"flow_seed{s}_full.txt"))][1:]
    return ([int(x[0]) for x in r], [int(x[2]) for x in r], [int(x[3]) for x in r])

# emerged = run stopped before the 8192 cap (hit the 40k-replicator stop)
def status(ep, a):
    emerged = ep[-1] < 8192
    A = sum(a); return emerged, A

fig, axes = plt.subplots(2, 5, figsize=(20, 8), sharey=True)
for s in range(10):
    ep, a, b = load(s)
    A = sum(a); B = sum(b); ratio = A / max(B, 1)
    emerged = ep[-1] < 8192
    ax = axes[s // 5][s % 5]
    ax.semilogy(ep, a, color="#1f77b4", lw=1, label="A→B")
    ax.semilogy(ep, b, color="#d62728", lw=1, label="B→A")
    tag = "EMERGED" if emerged else "no emergence"
    ax.set_title(f"seed {s} — {tag}\nA:B ratio = {ratio:.1f}×", fontsize=11)
    ax.grid(alpha=0.3, which="both")
    ax.set_xlabel("epoch")
    if s % 5 == 0:
        ax.set_ylabel("territory bytes / epoch (log)")
    if s == 0:
        ax.legend(loc="lower right", fontsize=8)
fig.suptitle("First-mover flow across 10 replicate runs (bff_noheads, 131,072 programs)\n"
             "A→B (blue) exceeds B→A (red) in every seed; emergence amplifies the gap",
             fontsize=14)
fig.tight_layout(rect=[0, 0, 1, 0.95])
fig.savefig(f"{OUT}/fig9_grid10_log.png", dpi=120)
plt.close(fig)

# individual files
for s in range(10):
    ep, a, b = load(s)
    A = sum(a); B = sum(b); ratio = A / max(B, 1); emerged = ep[-1] < 8192
    fig, ax = plt.subplots(figsize=(8, 4))
    ax.semilogy(ep, a, color="#1f77b4", lw=1, label="A→B")
    ax.semilogy(ep, b, color="#d62728", lw=1, label="B→A")
    ax.set_title(f"seed {s} — {'EMERGED' if emerged else 'no emergence'} — A:B {ratio:.1f}×")
    ax.set_xlabel("epoch"); ax.set_ylabel("territory bytes / epoch (log)")
    ax.grid(alpha=0.3, which="both"); ax.legend()
    fig.tight_layout(); fig.savefig(f"{OUT}/seeds/seed{s}_log.png", dpi=120); plt.close(fig)

print("wrote fig9_grid10_log.png and seeds/seed{0..9}_log.png")
