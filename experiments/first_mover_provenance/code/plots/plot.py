#!/usr/bin/env python3
"""Figures for the cubff 'Computational Life' replication (Euler runs)."""
import csv, os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

OUT = os.path.join(os.path.dirname(__file__), "figures")
os.makedirs(OUT, exist_ok=True)
TAPE = 64

def load(f):
    e, bpb, sr = [], [], []
    for r in csv.DictReader(open(f)):
        nprog = int(r["soup_size"])              # this column is program count, not bytes
        soup_bytes = nprog * TAPE
        e.append(int(r["epoch"]))
        bpb.append(int(r["brotli_size"]) * 8.0 / soup_bytes)   # bits per byte (random ~8)
        sr.append(int(r["number_selfreps"]))
    return e, bpb, sr

# ---------- Figure 1: the money shot — GPU paper-scale emergence ----------
e, bpb, sr = load("gpu_bff_noheads.csv")
fig, ax1 = plt.subplots(figsize=(8, 5))
c1, c2 = "#1f77b4", "#d62728"
ax1.plot(e, bpb, "-o", color=c1, ms=4, lw=2, label="Brotli bits/byte")
ax1.set_xlabel("epoch"); ax1.set_ylabel("Brotli bits per byte (order ↑ as it drops)", color=c1)
ax1.tick_params(axis="y", labelcolor=c1)
ax2 = ax1.twinx()
ax2.plot(e, sr, "-s", color=c2, ms=4, lw=2, label="self-replicators")
ax2.set_ylabel("# self-replicators (of 131,072)", color=c2)
ax2.tick_params(axis="y", labelcolor=c2)
ax1.axvspan(2300, 2850, color="gold", alpha=0.18)
ax1.text(2575, ax1.get_ylim()[1]*0.96, "emergence", ha="center", va="top", fontsize=9, color="#8a6d00")
ax1.set_title("Spontaneous emergence of self-replicators\nbff_noheads, 131,072 programs (GPU, RTX 2080 Ti)")
fig.tight_layout(); fig.savefig(f"{OUT}/fig1_gpu_emergence.png", dpi=140); plt.close(fig)

# ---------- Figure 2: emergence WITH vs WITHOUT mutation (CPU, bff) ----------
fig, ax = plt.subplots(figsize=(8, 5))
styles = {
    "emerge_bff_mut.csv":   ("with mutation",    "#2ca02c", "-o"),
    "emerge_bff_nomut.csv": ("without mutation", "#9467bd", "-s"),
}
for f, (lab, col, st) in styles.items():
    e, bpb, sr = load(f)
    ax.plot(e, bpb, st, color=col, ms=3, lw=2, label=lab)
    # mark the emergence point (last row = post-sweep) and annotate replicator count
    ax.annotate(f"{sr[-1]:,} replicators",
                xy=(e[-1], bpb[-1]), xytext=(e[-1]-1800, bpb[-1]+0.6),
                color=col, fontsize=9,
                arrowprops=dict(arrowstyle="->", color=col))
ax.set_xlabel("epoch"); ax.set_ylabel("Brotli bits per byte")
ax.set_title("Self-replicators emerge with AND without background mutation\nbff (heads), 65,536 programs (CPU)")
ax.legend(loc="lower left"); ax.grid(alpha=0.3)
fig.tight_layout(); fig.savefig(f"{OUT}/fig2_mutation_cpu.png", dpi=140); plt.close(fig)

# ---------- Figure 3: substrate / population dependence (bpb vs epoch) ----------
fig, ax = plt.subplots(figsize=(8.5, 5.5))
runs = [
    ("gpu_bff_noheads.csv",        "bff_noheads 131k (GPU) — emerges",    "#1f77b4", "-o"),
    ("emerge_bff_mut.csv",         "bff 65k +mut (CPU) — emerges",        "#2ca02c", "-s"),
    ("emerge_bff_nomut.csv",       "bff 65k -mut (CPU) — emerges",        "#9467bd", "-^"),
    ("emerge_bff_noheads_nomut.csv","bff_noheads 65k -mut (CPU) — no emergence","#ff7f0e", "--x"),
    ("res_forth_mut.csv",          "forth 32k (CPU) — no emergence",      "#8c564b", ":d"),
    ("res_subleq_mut.csv",         "subleq 32k (CPU) — no emergence",     "#7f7f7f", ":."),
]
for f, lab, col, st in runs:
    e, bpb, sr = load(f)
    ax.plot(e, bpb, st, color=col, ms=3, lw=1.8, label=lab)
ax.set_xlabel("epoch"); ax.set_ylabel("Brotli bits per byte (lower = self-replicators dominate)")
ax.set_title("Emergence depends on substrate and population size")
ax.legend(fontsize=8, loc="upper right"); ax.grid(alpha=0.3)
fig.tight_layout(); fig.savefig(f"{OUT}/fig3_substrate_population.png", dpi=140); plt.close(fig)

print("wrote:")
for p in sorted(os.listdir(OUT)):
    print(" ", os.path.join(OUT, p))
