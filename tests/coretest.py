#!/usr/bin/env python3
"""Fast native white-box checks of the actual arithmetic in pq137.c.
The board emulator still tests all MMIO, interrupt and MIDI behaviour.
"""
import pathlib
import subprocess
import tempfile

src=(pathlib.Path(__file__).resolve().parents[1]/'firmware/pq137.c').read_text()
def section(a,b):
    return src[src.index(a):src.index(b,src.index(a))]
state=section('struct st {','extern struct st S;')
tx=section('struct tx {','static void add(')
fx=section('static void cutoff(', '#define RT').replace(
    'static u32 stored_fx(u32 n) { return nibm(S.fx, n, sizeof fx_ratio - 1u); }','')
pitch=section('static void pitch(', '/* ---- punch:')
rat=section('static int pulse(', 'void hk_fast(')
kind=section('static int kind(', '\nstatic u32 lfo_of(').strip()
code=r'''
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
#define ALL_LEN 36u
#define RING 6u
#define CUT_MAX 80u
#define CC_MAX 8u
#define TX_MAX (CC_MAX+3u)
#define PAT_A 0x20000d54u
static u32 mem[16384];
#define M32(a) mem[((a)&0xffffu)>>2]
#define PCV M32(0x40000034u)
#define PWM M32(0x40012c34u)
#define IS_MO 1
''' + state + tx + r'''
static struct st S;
static u32 PLAYING, SEQ_SLIDE, SEQ_STEP, level, ringends;
static unsigned ticks, ons[32], offs[32], on_count, off_count;
static void gate_on(void){ if(!level){level=1;ons[on_count++]=ticks;} }
static void gate_off(void){ if(level){level=0;offs[off_count++]=ticks;} }
static int st_step_kind(u32 s){(void)s;return 2;}
static void ring_end(void){S.rg=0;gate_off();ringends++;}
''' + fx + pitch + rat + kind + r'''
static void check_gate(unsigned dur,unsigned n,unsigned hit){
 memset(&S,0,sizeof S); S.rn=n;S.rdur=dur;S.ssub=hit?5:1;S.hit=hit;
 on_count=off_count=ticks=level=0;PLAYING=1;SEQ_SLIDE=0;gate_on();
 for(ticks=1;ticks<=dur+5;ticks++)rat_tick();
 const unsigned slots[]={0,4,7,9,10,11};
 const unsigned count=hit?6:n;
 assert(on_count==count && off_count==count && !level && !S.rn);
 for(unsigned i=0;i<count;i++){
   unsigned slot=hit?slots[i]:i;
   assert(ons[i]==(slot*dur+n-1)/n);
   assert(offs[i]==((4*slot+1)*dur+4*n-1)/(4*n));
 }
}
static void check_transition(unsigned from,unsigned to,unsigned vb,unsigned note,unsigned val){
 memset(&S,0,sizeof S);memset(mem,0,sizeof mem);
 S.vb=vb;PCV=note*255;PWM=4000;
 M32(TF+0x2c)=0x1a3f;M32(TP+0x2c)=0x419f;
 fx_set(note,from);cutoff(1,val);
 if(vb)pitch(73);
 // Reference: previous live path reset the old carrier before setting the new one.
 struct st initial=S;u32 before[16384];memcpy(before,mem,sizeof mem);
 fx_set(note,0);fx_set(note,to);cutoff(1,val);
 u32 expected[]={PWM,PCV,M32(TF+0x28),M32(TF+0x2c),M32(TP+0x28),M32(TP+0x2c),S.fsc,S.psc,S.pcv,S.pset,S.pwm_base,S.applied};
 S=initial;memcpy(mem,before,sizeof mem);
 fx_set(note,to);cutoff(1,val);
 u32 got[]={PWM,PCV,M32(TF+0x28),M32(TF+0x2c),M32(TP+0x28),M32(TP+0x2c),S.fsc,S.psc,S.pcv,S.pset,S.pwm_base,S.applied};
 assert(!memcmp(expected,got,sizeof got));
}
int main(void){
 unsigned gates=0,transitions=0;
 for(unsigned d=48;d<=60000;d+=137){
  for(unsigned n=2;n<=12;n++){check_gate(d,n,0);gates++;}
  check_gate(d,12,10);gates++;
 }
 memset(&S,0,sizeof S);S.rn=4;S.rdur=1250;S.ssub=7;S.rg=1;
 ringends=0;level=0;for(ticks=1;ticks<=1250;ticks++)rat_tick();
 assert(ringends==1&&!S.rn&&!S.rg);
 for(unsigned a=0;a<13;a++)for(unsigned b=0;b<13;b++)for(unsigned v=0;v<2;v++)
   for(unsigned n=12;n<=48;n+=6)for(unsigned val=0;val<=1280;val+=320){check_transition(a,b,v,n,val);transitions++;}
 u32 m=1234567;
 for(unsigned i=0;i<65536;i++){m=m*1664525u+1013904223u;M32(PAT_A+0x34u)=m;
   for(unsigned b=0;b<16;b++)assert(kind(b)==((m>>(b+16)&1)?0:(m>>b&1)?2:1));}
 assert(TX_MAX>=CC_MAX+3u);
 printf("gate cases %u; carrier transitions %u; pattern-mask cases %u; resident state %zu bytes; MIDI packet buffer %zu bytes\n",gates,transitions,65536*16,sizeof(struct st),sizeof(struct tx));
}
'''
with tempfile.TemporaryDirectory() as d:
    p=pathlib.Path(d)/'core.c';exe=pathlib.Path(d)/'core'
    p.write_text(code)
    subprocess.check_call(['cc','-std=c11','-O2','-Wall','-Wextra',str(p),'-o',str(exe)])
    subprocess.check_call([str(exe)])
