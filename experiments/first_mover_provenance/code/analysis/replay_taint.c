/* Host-side taint-replay interpreter for cubff BFF (bff / bff_noheads).
 *
 * Reimplements the 12-op data path BYTE-IDENTICALLY to EvaluateOne in bff.inc.h,
 * plus a shadow taint array propagated in lockstep:
 *   init:      taint[i] = i             (byte-level origin; <64 = region A, 64..127 = B)
 *   mutation:  mutated byte -> taint = NOISE (200)
 *   kCopy01 .: tape[head1]=tape[head0] -> taint[head1]=taint[head0]
 *   kCopy10 ,: tape[head0]=tape[head1] -> taint[head0]=taint[head1]
 *   +,-,<,>,{,},[,]  : taint unchanged (no cross-region data write)
 *
 * Deterministic replay: given the start soup (a checkpoint) + the realized pairs
 * (pairs-log) + seed + mutation_prob, we reconstruct each reaction exactly and
 * carry the taint array.  No taint logic lives in the simulation itself.
 *
 * Build:  gcc -O3 -fopenmp replay_taint.c -o replay_taint
 * Usage:  replay_taint <checkpoint.dat> <pairs.bin> <epoch> <bff|bff_noheads> [out_soup.bin]
 *   prints: epoch num_pairs A2B B2A copies plus_minus noise_end
 *   if out_soup.bin given: writes the post-epoch soup (for byte-identity validation).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TAPE 64
#define NOISE 200

static inline uint64_t SplitMix64(uint64_t seed) {
  uint64_t z = seed + 0x9e3779b97f4a7c15ULL;
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

/* op kinds, matching bff.inc.h GetOpKind */
enum { kLoopStart, kLoopEnd, kPlus, kMinus, kCopy01, kCopy10,
       kDec0, kInc0, kDec1, kInc1, kNull, kNoop };

static inline int GetOpKind(uint8_t c) {
  switch (c) {
    case '[': return kLoopStart;  case ']': return kLoopEnd;
    case '+': return kPlus;       case '-': return kMinus;
    case '.': return kCopy01;     case ',': return kCopy10;
    case '<': return kDec0;       case '>': return kInc0;
    case '{': return kDec1;       case '}': return kInc1;
    case 0:   return kNull;       default:  return kNoop;
  }
}

typedef struct { uint64_t a2b, b2a, copies, plusminus, noise; } Counters;

/* Replay one reaction in place on tape[128], carrying taint[128].
 * lang_heads: 1 = bff (heads read from tape[0],tape[1], pc=2);
 *             0 = bff_noheads (heads start at 0, pc=0).
 * Mutation applied first, exactly as MutateAndRunPrograms. */
static void replay_one(uint8_t *tape, uint8_t *taint, uint64_t seed_epoch,
                       uint32_t num_programs, uint32_t index,
                       uint32_t mutation_prob, int lang_heads, Counters *c) {
  for (int i = 0; i < 2 * TAPE; i++) taint[i] = (uint8_t)i;
  /* mutation (pre-run), matching MutateAndRunPrograms loop over 2*TAPE bytes */
  for (int i = 0; i < 2 * TAPE; i++) {
    uint64_t rng = SplitMix64(((uint64_t)num_programs * seed_epoch + index) *
                                  (2 * TAPE) + i);
    uint8_t repl = rng & 0xFF;
    uint64_t prob = (rng >> 8) & ((1ULL << 30) - 1);
    if (prob < mutation_prob) { tape[i] = repl; taint[i] = NOISE; }
  }
  int head0, head1, pc;
  if (lang_heads) { head0 = tape[0] % (2 * TAPE); head1 = tape[1] % (2 * TAPE); pc = 2; }
  else            { head0 = 2 * TAPE; head1 = 2 * TAPE; pc = 0; }

  for (int step = 0; step < 8 * 1024; step++) {
    head0 &= (2 * TAPE - 1);
    head1 &= (2 * TAPE - 1);
    uint8_t cmd = tape[pc];
    int nz = 1;  /* whether op "counted" (matches EvaluateOne return), unused here */
    switch (GetOpKind(cmd)) {
      case kDec0: head0--; break;
      case kInc0: head0++; break;
      case kDec1: head1--; break;
      case kInc1: head1++; break;
      case kPlus:  tape[head0]++; c->plusminus++; break;       /* taint unchanged */
      case kMinus: tape[head0]--; c->plusminus++; break;       /* taint unchanged */
      case kCopy01: tape[head1] = tape[head0]; taint[head1] = taint[head0]; c->copies++; break;
      case kCopy10: tape[head0] = tape[head1]; taint[head0] = taint[head1]; c->copies++; break;
      case kLoopStart:
        if (GetOpKind(tape[head0]) == kNull) {
          int scanclosed = 1; pc++;
          for (; pc < 2 * TAPE && scanclosed > 0; pc++) {
            if (GetOpKind(tape[pc]) == kLoopEnd) scanclosed--;
            if (GetOpKind(tape[pc]) == kLoopStart) scanclosed++;
          }
          pc--;
          if (scanclosed != 0) pc = 2 * TAPE;
        }
        break;
      case kLoopEnd:
        if (GetOpKind(tape[head0]) != kNull) {
          int scanopen = 1; pc--;
          for (; pc >= 0 && scanopen > 0; pc--) {
            if (GetOpKind(tape[pc]) == kLoopEnd) scanopen++;
            if (GetOpKind(tape[pc]) == kLoopStart) scanopen--;
          }
          pc++;
          if (scanopen != 0) pc = -1;
        }
        break;
      default: nz = 0; break;  /* kNoop / kNull: no data write, no taint move */
    }
    (void)nz;
    if (pc < 0) break;
    pc++;
    if (pc >= 2 * TAPE) break;
  }
  /* readout */
  for (int k = TAPE; k < 2 * TAPE; k++)
    if (taint[k] < TAPE) c->a2b++;                 /* B-territory holding A-origin */
  for (int k = 0; k < TAPE; k++)
    if (taint[k] >= TAPE && taint[k] < 2 * TAPE) c->b2a++;  /* A-territory holding B-origin */
  for (int k = 0; k < 2 * TAPE; k++)
    if (taint[k] == NOISE) c->noise++;
}

int main(int argc, char **argv) {
  if (argc < 5) {
    fprintf(stderr, "usage: %s <checkpoint.dat> <pairs.bin> <epoch> <bff|bff_noheads> [out_soup.bin]\n", argv[0]);
    return 1;
  }
  const char *ckpt_path = argv[1];
  const char *pairs_path = argv[2];
  uint64_t target_epoch = strtoull(argv[3], NULL, 10);
  int lang_heads = strcmp(argv[4], "bff") == 0 ? 1 : 0;
  const char *out_soup = argc > 5 ? argv[5] : NULL;

  /* load checkpoint: reset_index:u64, num_programs:u64, epoch:u64, soup */
  FILE *cf = fopen(ckpt_path, "rb");
  if (!cf) { perror("checkpoint"); return 1; }
  uint64_t hdr[3];
  if (fread(hdr, sizeof(uint64_t), 3, cf) != 3) { fprintf(stderr, "bad ckpt\n"); return 1; }
  uint64_t num_programs = hdr[1];
  uint8_t *soup = malloc(num_programs * TAPE);
  if (fread(soup, 1, num_programs * TAPE, cf) != num_programs * TAPE) { fprintf(stderr, "short ckpt\n"); return 1; }
  fclose(cf);

  /* open pairs.bin: "CUBFFPRS" + num_programs + seed + mutation_prob, then records */
  FILE *pf = fopen(pairs_path, "rb");
  if (!pf) { perror("pairs"); return 1; }
  char magic[8];
  if (fread(magic, 1, 8, pf) != 8 || memcmp(magic, "CUBFFPRS", 8)) { fprintf(stderr, "bad pairs magic\n"); return 1; }
  uint64_t phdr[3];
  if (fread(phdr, sizeof(uint64_t), 3, pf) != 3) { fprintf(stderr, "bad pairs hdr\n"); return 1; }
  uint64_t seed_param = phdr[1];
  uint32_t mutation_prob = (uint32_t)phdr[2];

  /* read first record to learn the (constant) num_pairs, then direct-seek */
  long base = ftell(pf);
  uint64_t rec0[2];
  if (fread(rec0, sizeof(uint64_t), 2, pf) != 2) { fprintf(stderr, "no records\n"); return 1; }
  uint64_t num_pairs = rec0[1];
  long stride = 16 + (long)num_pairs * 8;
  if (fseek(pf, base + (long)target_epoch * stride, SEEK_SET) != 0) { fprintf(stderr, "seek\n"); return 1; }
  uint64_t rh[2];
  if (fread(rh, sizeof(uint64_t), 2, pf) != 2) { fprintf(stderr, "epoch %llu missing\n", (unsigned long long)target_epoch); return 1; }
  if (rh[0] != target_epoch) { fprintf(stderr, "epoch mismatch: got %llu want %llu (variable stride?)\n",
                                       (unsigned long long)rh[0], (unsigned long long)target_epoch); return 1; }
  uint64_t np = rh[1];
  uint32_t *pairs = malloc(np * 2 * sizeof(uint32_t));
  if (fread(pairs, sizeof(uint32_t), np * 2, pf) != np * 2) { fprintf(stderr, "short pairs rec\n"); return 1; }
  fclose(pf);

  uint64_t seed_epoch = SplitMix64(SplitMix64(seed_param) ^ SplitMix64(target_epoch));

  Counters total = {0, 0, 0, 0, 0};
  uint8_t *out = out_soup ? malloc(num_programs * TAPE) : NULL;
  if (out) memcpy(out, soup, num_programs * TAPE);

  #pragma omp parallel
  {
    Counters loc = {0, 0, 0, 0, 0};
    uint8_t tape[2 * TAPE], taint[2 * TAPE];
    #pragma omp for schedule(static)
    for (uint64_t i = 0; i < np; i++) {
      uint32_t p1 = pairs[2 * i], p2 = pairs[2 * i + 1];
      memcpy(tape, soup + (uint64_t)p1 * TAPE, TAPE);
      memcpy(tape + TAPE, soup + (uint64_t)p2 * TAPE, TAPE);
      replay_one(tape, taint, seed_epoch, (uint32_t)num_programs, (uint32_t)i,
                 mutation_prob, lang_heads, &loc);
      if (out) {  /* writeback for validation */
        memcpy(out + (uint64_t)p1 * TAPE, tape, TAPE);
        memcpy(out + (uint64_t)p2 * TAPE, tape + TAPE, TAPE);
      }
    }
    #pragma omp critical
    {
      total.a2b += loc.a2b; total.b2a += loc.b2a; total.copies += loc.copies;
      total.plusminus += loc.plusminus; total.noise += loc.noise;
    }
  }

  printf("%llu %llu %llu %llu %llu %llu %llu\n",
         (unsigned long long)target_epoch, (unsigned long long)np,
         (unsigned long long)total.a2b, (unsigned long long)total.b2a,
         (unsigned long long)total.copies, (unsigned long long)total.plusminus,
         (unsigned long long)total.noise);

  if (out) {
    FILE *of = fopen(out_soup, "wb");
    /* mirror checkpoint header so cmp against the next .dat works on the soup body */
    fwrite(out, 1, num_programs * TAPE, of);
    fclose(of);
  }
  return 0;
}
