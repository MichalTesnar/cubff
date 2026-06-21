/* Forward-walk the WHOLE run from ckpt<0>, emit per-epoch taint flow, and
 * self-validate against every 128-epoch checkpoint along the way.
 * Same validated data path as replay_range.c.
 *
 * Build: gcc -O3 -fopenmp replay_full.c -o replay_full
 * Usage: replay_full <ckptdir> <pairs.bin> <bff|bff_noheads> <end_epoch>
 *   stdout: "epoch num_pairs a2b b2a copies plusminus noise" per epoch
 *   stderr: validation result at each checkpoint (exits 2 on mismatch)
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
typedef struct{uint64_t a2b,b2a,copies,pm,noise;}C;

static void one(uint8_t*tape,uint8_t*taint,uint64_t se,uint32_t np,uint32_t idx,uint32_t mp,int heads,C*c){
  for(int i=0;i<2*TAPE;i++)taint[i]=(uint8_t)i;
  for(int i=0;i<2*TAPE;i++){uint64_t r=SplitMix64(((uint64_t)np*se+idx)*(2*TAPE)+i);uint8_t rp=r&0xFF;uint64_t pr=(r>>8)&((1ULL<<30)-1);if(pr<mp){tape[i]=rp;taint[i]=NOISE;}}
  int h0,h1,pc; if(heads){h0=tape[0]%(2*TAPE);h1=tape[1]%(2*TAPE);pc=2;}else{h0=2*TAPE;h1=2*TAPE;pc=0;}
  for(int s=0;s<8*1024;s++){
    h0&=(2*TAPE-1);h1&=(2*TAPE-1);int k=GetOpKind(tape[pc]);
    if(k==kDec0)h0--;else if(k==kInc0)h0++;else if(k==kDec1)h1--;else if(k==kInc1)h1++;
    else if(k==kPlus){tape[h0]++;c->pm++;}else if(k==kMinus){tape[h0]--;c->pm++;}
    else if(k==kCopy01){tape[h1]=tape[h0];taint[h1]=taint[h0];c->copies++;}
    else if(k==kCopy10){tape[h0]=tape[h1];taint[h0]=taint[h1];c->copies++;}
    else if(k==kLoopStart){if(GetOpKind(tape[h0])==kNull){int sc=1;pc++;for(;pc<2*TAPE&&sc>0;pc++){if(GetOpKind(tape[pc])==kLoopEnd)sc--;if(GetOpKind(tape[pc])==kLoopStart)sc++;}pc--;if(sc!=0)pc=2*TAPE;}}
    else if(k==kLoopEnd){if(GetOpKind(tape[h0])!=kNull){int so=1;pc--;for(;pc>=0&&so>0;pc--){if(GetOpKind(tape[pc])==kLoopEnd)so++;if(GetOpKind(tape[pc])==kLoopStart)so--;}pc++;if(so!=0)pc=-1;}}
    if(pc<0)break;pc++;if(pc>=2*TAPE)break;
  }
  for(int k=TAPE;k<2*TAPE;k++)if(taint[k]<TAPE)c->a2b++;
  for(int k=0;k<TAPE;k++)if(taint[k]>=TAPE&&taint[k]<2*TAPE)c->b2a++;
  for(int k=0;k<2*TAPE;k++)if(taint[k]==NOISE)c->noise++;
}
static uint8_t*load(const char*p,uint64_t*n){FILE*f=fopen(p,"rb");if(!f){perror(p);exit(1);}uint64_t h[3];if(fread(h,8,3,f)!=3)exit(1);*n=h[1];uint8_t*s=malloc(*n*TAPE);if(fread(s,1,*n*TAPE,f)!=*n*TAPE)exit(1);fclose(f);return s;}

int main(int argc,char**argv){
  if(argc<5){fprintf(stderr,"usage: %s <ckptdir> <pairs.bin> <bff|bff_noheads> <end_epoch>\n",argv[0]);return 1;}
  const char*dir=argv[1]; int heads=strcmp(argv[3],"bff")==0; uint64_t end_e=strtoull(argv[4],0,10);
  char path[4096]; snprintf(path,sizeof path,"%s/%010d.dat",dir,0);
  uint64_t np_g; uint8_t*soup=load(path,&np_g);
  FILE*pf=fopen(argv[2],"rb");if(!pf){perror("pairs");return 1;}
  char mg[8];uint64_t ph[3];if(fread(mg,1,8,pf)!=8||memcmp(mg,"CUBFFPRS",8)){fprintf(stderr,"bad magic\n");return 1;}
  if(fread(ph,8,3,pf)!=3){return 1;} uint64_t seedp=ph[1];uint32_t mp=(uint32_t)ph[2];
  long base=ftell(pf);uint64_t r0[2];if(fread(r0,8,2,pf)!=2){return 1;}uint64_t npair=r0[1];long stride=16+(long)npair*8;
  uint32_t*pairs=malloc(npair*2*4);
  printf("epoch num_pairs a2b b2a copies plusminus noise\n");
  int bad=0;
  for(uint64_t e=1;e<=end_e;e++){
    fseek(pf,base+(long)e*stride,SEEK_SET);uint64_t rh[2];
    if(fread(rh,8,2,pf)!=2||rh[0]!=e){fprintf(stderr,"epoch %llu missing\n",(unsigned long long)e);break;}
    uint64_t np=rh[1];if(fread(pairs,4,np*2,pf)!=np*2){break;}
    uint64_t se=SplitMix64(SplitMix64(seedp)^SplitMix64(e));
    C tot={0,0,0,0,0};
    #pragma omp parallel
    { C loc={0,0,0,0,0}; uint8_t tp[2*TAPE],tn[2*TAPE];
      #pragma omp for schedule(static)
      for(uint64_t i=0;i<np;i++){uint32_t p1=pairs[2*i],p2=pairs[2*i+1];memcpy(tp,soup+(uint64_t)p1*TAPE,TAPE);memcpy(tp+TAPE,soup+(uint64_t)p2*TAPE,TAPE);one(tp,tn,se,(uint32_t)np_g,(uint32_t)i,mp,heads,&loc);memcpy(soup+(uint64_t)p1*TAPE,tp,TAPE);memcpy(soup+(uint64_t)p2*TAPE,tp+TAPE,TAPE);}
      #pragma omp critical
      {tot.a2b+=loc.a2b;tot.b2a+=loc.b2a;tot.copies+=loc.copies;tot.pm+=loc.pm;tot.noise+=loc.noise;}
    }
    printf("%llu %llu %llu %llu %llu %llu %llu\n",(unsigned long long)e,(unsigned long long)np,(unsigned long long)tot.a2b,(unsigned long long)tot.b2a,(unsigned long long)tot.copies,(unsigned long long)tot.pm,(unsigned long long)tot.noise);
    if(e%128==0){
      snprintf(path,sizeof path,"%s/%010llu.dat",dir,(unsigned long long)e);
      FILE*tf=fopen(path,"rb"); if(tf){fclose(tf); uint64_t n2;uint8_t*ref=load(path,&n2);int ok=(n2==np_g)&&memcmp(ref,soup,np_g*TAPE)==0;free(ref);fprintf(stderr,"  validate @%llu: %s\n",(unsigned long long)e,ok?"OK":"MISMATCH");if(!ok)bad=1;}
    }
  }
  fclose(pf);
  return bad?2:0;
}
