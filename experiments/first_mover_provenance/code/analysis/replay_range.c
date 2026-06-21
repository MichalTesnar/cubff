/* Forward-replay a contiguous range of epochs from one checkpoint, advancing the
 * soup in memory (write-back) so every epoch's taint flow is computed exactly.
 * Same byte-identical data path as replay_taint.c; validates the final soup
 * against the real next checkpoint.
 *
 * Build: gcc -O3 -fopenmp replay_range.c -o replay_range
 * Usage: replay_range <start_ckpt.dat> <next_ckpt.dat|none> <pairs.bin> <start_epoch> <end_epoch> <bff|bff_noheads>
 *   prints one line per epoch: epoch num_pairs a2b b2a copies plusminus noise
 *   (validation result to stderr)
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

static void replay_one(uint8_t *tape, uint8_t *taint, uint64_t seed_epoch,
                       uint32_t num_programs, uint32_t index,
                       uint32_t mutation_prob, int lang_heads, Counters *c) {
  for (int i = 0; i < 2 * TAPE; i++) taint[i] = (uint8_t)i;
  for (int i = 0; i < 2 * TAPE; i++) {
    uint64_t rng = SplitMix64(((uint64_t)num_programs * seed_epoch + index) * (2 * TAPE) + i);
    uint8_t repl = rng & 0xFF;
    uint64_t prob = (rng >> 8) & ((1ULL << 30) - 1);
    if (prob < mutation_prob) { tape[i] = repl; taint[i] = NOISE; }
  }
  int head0, head1, pc;
  if (lang_heads) { head0 = tape[0] % (2 * TAPE); head1 = tape[1] % (2 * TAPE); pc = 2; }
  else            { head0 = 2 * TAPE; head1 = 2 * TAPE; pc = 0; }
  for (int step = 0; step < 8 * 1024; step++) {
    head0 &= (2 * TAPE - 1); head1 &= (2 * TAPE - 1);
    switch (GetOpKind(tape[pc])) {
      case kDec0: head0--; break;  case kInc0: head0++; break;
      case kDec1: head1--; break;  case kInc1: head1++; break;
      case kPlus:  tape[head0]++; c->plusminus++; break;
      case kMinus: tape[head0]--; c->plusminus++; break;
      case kCopy01: tape[head1] = tape[head0]; taint[head1] = taint[head0]; c->copies++; break;
      case kCopy10: tape[head0] = tape[head1]; taint[head0] = taint[head1]; c->copies++; break;
      case kLoopStart:
        if (GetOpKind(tape[head0]) == kNull) {
          int scanclosed = 1; pc++;
          for (; pc < 2 * TAPE && scanclosed > 0; pc++) {
            if (GetOpKind(tape[pc]) == kLoopEnd) scanclosed--;
            if (GetOpKind(tape[pc]) == kLoopStart) scanclosed++;
          }
          pc--; if (scanclosed != 0) pc = 2 * TAPE;
        }
        break;
      case kLoopEnd:
        if (GetOpKind(tape[head0]) != kNull) {
          int scanopen = 1; pc--;
          for (; pc >= 0 && scanopen > 0; pc--) {
            if (GetOpKind(tape[pc]) == kLoopEnd) scanopen++;
            if (GetOpKind(tape[pc]) == kLoopStart) scanopen--;
          }
          pc++; if (scanopen != 0) pc = -1;
        }
        break;
      default: break;
    }
    if (pc < 0) break;
    pc++;
    if (pc >= 2 * TAPE) break;
  }
  for (int k = TAPE; k < 2 * TAPE; k++) if (taint[k] < TAPE) c->a2b++;
  for (int k = 0; k < TAPE; k++) if (taint[k] >= TAPE && taint[k] < 2 * TAPE) c->b2a++;
  for (int k = 0; k < 2 * TAPE; k++) if (taint[k] == NOISE) c->noise++;
}

static uint8_t *load_ckpt(const char *path, uint64_t *num_programs) {
  FILE *f = fopen(path, "rb");
  if (!f) { perror(path); exit(1); }
  uint64_t hdr[3];
  if (fread(hdr, sizeof(uint64_t), 3, f) != 3) { fprintf(stderr, "bad ckpt %s\n", path); exit(1); }
  *num_programs = hdr[1];
  uint8_t *soup = malloc(*num_programs * TAPE);
  if (fread(soup, 1, *num_programs * TAPE, f) != *num_programs * TAPE) { fprintf(stderr, "short ckpt\n"); exit(1); }
  fclose(f);
  return soup;
}

int main(int argc, char **argv) {
  if (argc < 7) {
    fprintf(stderr, "usage: %s <start_ckpt> <next_ckpt|none> <pairs.bin> <start_epoch> <end_epoch> <bff|bff_noheads>\n", argv[0]);
    return 1;
  }
  uint64_t num_programs;
  uint8_t *soup = load_ckpt(argv[1], &num_programs);
  const char *next_ckpt = strcmp(argv[2], "none") ? argv[2] : NULL;
  uint64_t start_e = strtoull(argv[4], NULL, 10), end_e = strtoull(argv[5], NULL, 10);
  int lang_heads = strcmp(argv[6], "bff") == 0 ? 1 : 0;

  FILE *pf = fopen(argv[3], "rb");
  if (!pf) { perror("pairs"); return 1; }
  char magic[8]; uint64_t phdr[3];
  if (fread(magic, 1, 8, pf) != 8 || memcmp(magic, "CUBFFPRS", 8)) { fprintf(stderr, "bad pairs magic\n"); return 1; }
  if (fread(phdr, sizeof(uint64_t), 3, pf) != 3) { fprintf(stderr, "bad pairs hdr\n"); return 1; }
  uint64_t seed_param = phdr[1];
  uint32_t mutation_prob = (uint32_t)phdr[2];
  long base = ftell(pf);
  uint64_t rec0[2];
  if (fread(rec0, sizeof(uint64_t), 2, pf) != 2) { fprintf(stderr, "no records\n"); return 1; }
  uint64_t num_pairs = rec0[1];
  long stride = 16 + (long)num_pairs * 8;
  uint32_t *pairs = malloc(num_pairs * 2 * sizeof(uint32_t));

  for (uint64_t e = start_e; e <= end_e; e++) {
    fseek(pf, base + (long)e * stride, SEEK_SET);
    uint64_t rh[2];
    if (fread(rh, sizeof(uint64_t), 2, pf) != 2 || rh[0] != e) { fprintf(stderr, "epoch %llu missing/mismatch\n", (unsigned long long)e); return 1; }
    uint64_t np = rh[1];
    if (fread(pairs, sizeof(uint32_t), np * 2, pf) != np * 2) { fprintf(stderr, "short rec\n"); return 1; }
    uint64_t seed_epoch = SplitMix64(SplitMix64(seed_param) ^ SplitMix64(e));

    Counters total = {0, 0, 0, 0, 0};
    #pragma omp parallel
    {
      Counters loc = {0, 0, 0, 0, 0};
      uint8_t tape[2 * TAPE], taint[2 * TAPE];
      #pragma omp for schedule(static)
      for (uint64_t i = 0; i < np; i++) {
        uint32_t p1 = pairs[2 * i], p2 = pairs[2 * i + 1];
        memcpy(tape, soup + (uint64_t)p1 * TAPE, TAPE);
        memcpy(tape + TAPE, soup + (uint64_t)p2 * TAPE, TAPE);
        replay_one(tape, taint, seed_epoch, (uint32_t)num_programs, (uint32_t)i, mutation_prob, lang_heads, &loc);
        memcpy(soup + (uint64_t)p1 * TAPE, tape, TAPE);          /* write-back: advance state */
        memcpy(soup + (uint64_t)p2 * TAPE, tape + TAPE, TAPE);
      }
      #pragma omp critical
      { total.a2b += loc.a2b; total.b2a += loc.b2a; total.copies += loc.copies;
        total.plusminus += loc.plusminus; total.noise += loc.noise; }
    }
    printf("%llu %llu %llu %llu %llu %llu %llu\n", (unsigned long long)e, (unsigned long long)np,
           (unsigned long long)total.a2b, (unsigned long long)total.b2a,
           (unsigned long long)total.copies, (unsigned long long)total.plusminus,
           (unsigned long long)total.noise);
  }
  fclose(pf);

  if (next_ckpt) {
    uint64_t n2; uint8_t *ref = load_ckpt(next_ckpt, &n2);
    int ok = (n2 == num_programs) && memcmp(ref, soup, num_programs * TAPE) == 0;
    fprintf(stderr, "validation @ end_epoch %llu vs %s: %s\n",
            (unsigned long long)end_e, next_ckpt, ok ? "BYTE-IDENTICAL" : "MISMATCH");
    if (!ok) return 2;
  }
  return 0;
}
