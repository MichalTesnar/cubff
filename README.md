# CuBFF — execution-asymmetry fork

> Fork of [paradigms-of-intelligence/cubff](https://github.com/paradigms-of-intelligence/cubff)
> — the code behind *Computational Life: How Well-formed, Self-replicating Programs
> Emerge from Simple Interaction* ([arXiv:2406.19108](https://arxiv.org/abs/2406.19108)).
> Companion blog post — **Computational Evolution**:
> <https://michaltesnar.github.io/projects/cubff/> *(publishes soon).*

This fork studies the **execution asymmetry** in the BFF "primordial soup": in a
pairwise reaction the program that runs first copies itself into its partner more
than the reverse. It adds **two changes**, each behind an **opt-in flag** so the
default cubff dynamics are byte-for-byte unchanged. All experiment data, analysis
code, and figures live under [`experiments/`](experiments/).

### 1. Provenance tracking — *who copies into whom* (`--pairs_log`)

Logs the realized interaction pairs each epoch so the cross-region byte flow can
be reconstructed offline by a shadow-taint replay (data path byte-identical to the
kernel, validated against checkpoints). The result is a **universal first-mover
advantage**: the first-slot program (A) copies into its partner's territory (B)
far more than B→A — ratio **3.6–43× across 10 seeds**, present from epoch 1 and
exploding at emergence.

- **Code:** `--pairs_log` flag (`common.h`, `common_language.h`, `main.cc`) + offline taint replay in [`experiments/first_mover_provenance/code/`](experiments/first_mover_provenance/code/)
- **Results & writeup:** [`experiments/first_mover_provenance/`](experiments/first_mover_provenance/)

![A→B vs B→A bytes copied per epoch (log scale): A→B dominates and spikes at emergence](experiments/first_mover_provenance/figures/fig5_firstmover_log.png)

### 2. Symmetric pairing — removing the positional lottery (`--symmetric_pairing`)

Runs every reaction in **both** orders `[a|b]` and `[b|a]` and keeps each second
half, removing the first-mover *positional lottery* while preserving leader→follower
copy directionality (soup size unchanged). **Life still emerges** (3/10 seeds,
punctuated) — isolating *directionality* (load-bearing) from *which slot goes
first* (not). The reaction is isolated in the `RunSymmetricPairing` helper; the
default code path is untouched.

- **Code:** `--symmetric_pairing` flag → `RunSymmetricPairing` in `common_language.h`
- **Results & writeup:** [`experiments/symmetric_pairing/`](experiments/symmetric_pairing/)

![Symmetric pairing seed 4: self-replicators spike to ~120k as Brotli size collapses](experiments/symmetric_pairing/figures/symmetric_replication.png)

See [`experiments/README.md`](experiments/) for the full overview and how the two
experiments connect.

---

## Upstream CuBFF

This project provides a (optionally) CUDA-based implementation of a
self-modifying soup of programs which show emergence of self-replicators. Most
experiments in the "Computational Life: How Well-formed, Self-replicating Programs 
Emerge from Simple Interaction" paper (arxiv link (https://arxiv.org/abs/2406.19108) were done using this code.

## Dependencies
On debian-based systems, install `build-essential` and `libbrotli-dev` (and optionally CUDA):

  `sudo apt install build-essential libbrotli-dev`

On Arch Linux, install the `brotli` and `base-devel` packages.

The project also provides a `flake.nix` file, so you may also make the
dependencies available with Nix using `nix develop`.

## Run instructions

Compile the code by running `make` (for the CUDA-enabled version) or `make
CUDA=0`.

You can then run a simulation, for example with

  `bin/main --lang bff_noheads`

The file `cubff.py` provides an example of how to use the Python bindings.

