/* Decompose copy ops vs net territory transfer, to explain the gap between the
 * copy-ops line and the A->B/B->A areas.  Same validated data path as replay_range.
 * Forward-walks start_e..end_e from a checkpoint; per epoch prints:
 *   epoch copies gross_a2b gross_b2a noncross net_a2b net_b2a
 *     copies    = total . and , executed
 *     gross_a2b = copy events writing an A-origin byte into a B position
 *     gross_b2a = copy events writing a B-origin byte into an A position
 *     noncross  = all other copy events (intra-region, same-origin, NOISE src)
 *     net_a2b/net_b2a = final surviving taint readout (the plotted areas)
 * Build: gcc -O3 -fopenmp replay_decomp.c -o replay_decomp
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define TAPE 64
#define NOISE 200

static inline uint64_t SplitMix64(uint64_t s){uint64_t z=s+0x9e3779b97f4a7c15ULL;z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;z=(z^(z>>27))*0x94d049bb133111ebULL;return z^(z>>31);}
enum{kLoopStart,kLoopEnd,kPlus,kMinus,kCopy01,kCopy10,kDec0,kInc0,kDec1,kInc1,kNull,kNoop};
static inline int GetOpKind(uint8_t c){switch(c){case '[':return kLoopStart;case ']':return kLoopEnd;case '+':return kPlus;case '-':return kMinus;case '.':return kCopy01;case ',':return kCopy10;case '<':return kDec0;case '>':return kInc0;case '{':return kDec1;case '}':return kInc1;case 0:return kNull;default:return kNoop;}}

typedef struct{uint64_t copies,gross_a2b,gross_b2a,noncross,net_a2b,net_b2a;}C;

static void one(uint8_t*tape,uint8_t*taint,uint64_t se,uint32_t np,uint32_t idx,uint32_t mp,int heads,C*c){
  for(int i=0;i<2*TAPE;i++)taint[i]=(uint8_t)i;
  for(int i=0;i<2*TAPE;i++){uint64_t r=SplitMix64(((uint64_t)np*se+idx)*(2*TAPE)+i);uint8_t rp=r&0xFF;uint64_t pr=(r>>8)&((1ULL<<30)-1);if(pr<mp){tape[i]=rp;taint[i]=NOISE;}}
  int h0,h1,pc;
  if(heads){h0=tape[0]%(2*TAPE);h1=tape[1]%(2*TAPE);pc=2;}else{h0=2*TAPE;h1=2*TAPE;pc=0;}
  for(int s=0;s<8*1024;s++){
    h0&=(2*TAPE-1);h1&=(2*TAPE-1);
    int k=GetOpKind(tape[pc]);
    if(k==kDec0)h0--;else if(k==kInc0)h0++;else if(k==kDec1)h1--;else if(k==kInc1)h1++;
    else if(k==kPlus)tape[h0]++;else if(k==kMinus)tape[h0]--;
    else if(k==kCopy01||k==kCopy10){
      int src=(k==kCopy01)?h0:h1, dst=(k==kCopy01)?h1:h0;
      uint8_t so=taint[src];
      c->copies++;
      if(so<TAPE && dst>=TAPE) c->gross_a2b++;            /* A-origin byte -> B position */
      else if(so>=TAPE && so<2*TAPE && dst<TAPE) c->gross_b2a++;  /* B-origin byte -> A position */
      else c->noncross++;
      tape[dst]=tape[src]; taint[dst]=taint[src];
    }
    else if(k==kLoopStart){if(GetOpKind(tape[h0])==kNull){int sc=1;pc++;for(;pc<2*TAPE&&sc>0;pc++){if(GetOpKind(tape[pc])==kLoopEnd)sc--;if(GetOpKind(tape[pc])==kLoopStart)sc++;}pc--;if(sc!=0)pc=2*TAPE;}}
    else if(k==kLoopEnd){if(GetOpKind(tape[h0])!=kNull){int so2=1;pc--;for(;pc>=0&&so2>0;pc--){if(GetOpKind(tape[pc])==kLoopEnd)so2++;if(GetOpKind(tape[pc])==kLoopStart)so2--;}pc++;if(so2!=0)pc=-1;}}
    if(pc<0)break; pc++; if(pc>=2*TAPE)break;
  }
  for(int k2=TAPE;k2<2*TAPE;k2++)if(taint[k2]<TAPE)c->net_a2b++;
  for(int k2=0;k2<TAPE;k2++)if(taint[k2]>=TAPE&&taint[k2]<2*TAPE)c->net_b2a++;
}

static uint8_t*load(const char*p,uint64_t*n){FILE*f=fopen(p,"rb");if(!f){perror(p);exit(1);}uint64_t h[3];if(fread(h,8,3,f)!=3){exit(1);}*n=h[1];uint8_t*s=malloc(*n*TAPE);if(fread(s,1,*n*TAPE,f)!=*n*TAPE){exit(1);}fclose(f);return s;}

int main(int argc,char**argv){
  if(argc<6){fprintf(stderr,"usage: %s <start_ckpt> <pairs.bin> <start_e> <end_e> <bff|bff_noheads>\n",argv[0]);return 1;}
  uint64_t np_g; uint8_t*soup=load(argv[1],&np_g);
  uint64_t s_e=strtoull(argv[3],0,10),e_e=strtoull(argv[4],0,10); int heads=strcmp(argv[5],"bff")==0;
  FILE*pf=fopen(argv[2],"rb");char mg[8];uint64_t ph[3];fread(mg,1,8,pf);fread(ph,8,3,pf);
  uint64_t seedp=ph[1];uint32_t mp=(uint32_t)ph[2];long base=ftell(pf);uint64_t r0[2];fread(r0,8,2,pf);
  uint64_t npair=r0[1];long stride=16+(long)npair*8;uint32_t*pairs=malloc(npair*2*4);
  printf("epoch copies gross_a2b gross_b2a noncross net_a2b net_b2a\n");
  for(uint64_t e=s_e;e<=e_e;e++){
    fseek(pf,base+(long)e*stride,SEEK_SET);uint64_t rh[2];fread(rh,8,2,pf);if(rh[0]!=e){fprintf(stderr,"epoch %llu mismatch\n",(unsigned long long)e);return 1;}
    uint64_t np=rh[1];fread(pairs,4,np*2,pf);uint64_t se=SplitMix64(SplitMix64(seedp)^SplitMix64(e));
    C tot={0,0,0,0,0,0};
    #pragma omp parallel
    { C loc={0,0,0,0,0,0}; uint8_t tp[2*TAPE],tn[2*TAPE];
      #pragma omp for schedule(static)
      for(uint64_t i=0;i<np;i++){uint32_t p1=pairs[2*i],p2=pairs[2*i+1];memcpy(tp,soup+(uint64_t)p1*TAPE,TAPE);memcpy(tp+TAPE,soup+(uint64_t)p2*TAPE,TAPE);one(tp,tn,se,(uint32_t)np_g,(uint32_t)i,mp,heads,&loc);memcpy(soup+(uint64_t)p1*TAPE,tp,TAPE);memcpy(soup+(uint64_t)p2*TAPE,tp+TAPE,TAPE);}
      #pragma omp critical
      {tot.copies+=loc.copies;tot.gross_a2b+=loc.gross_a2b;tot.gross_b2a+=loc.gross_b2a;tot.noncross+=loc.noncross;tot.net_a2b+=loc.net_a2b;tot.net_b2a+=loc.net_b2a;}
    }
    printf("%llu %llu %llu %llu %llu %llu %llu\n",(unsigned long long)e,(unsigned long long)tot.copies,(unsigned long long)tot.gross_a2b,(unsigned long long)tot.gross_b2a,(unsigned long long)tot.noncross,(unsigned long long)tot.net_a2b,(unsigned long long)tot.net_b2a);
  }
  return 0;
}
