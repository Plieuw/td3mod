// LFO per noot: alleen op de noten waar hij aan staat, doorlopende golf, opslag (live: lfolive.mjs)
import {boot,midi,hang,ok,finish} from './bord.mjs';
const b=await boot(),{fine}=b;
const T0=b.timers[0x40012c00],pwm=()=>T0.chcv[0],lo=pwm(),amp=(0x1a3f-lo)*43/127;
const lf=()=>[...b.e.mem_read(0x20001ac0,8)],dp=()=>[...b.e.mem_read(0x20001ac8,8)],step=()=>b.u32(0x20000420);
const FN=k=>{b.dn(3);b.tap(k);b.up(3)},SPEED=k=>{b.dn(3);b.dn(19);b.tap(k);b.up(19);b.up(3)},DEPTH=k=>{b.dn(3);b.dn(20);b.tap(k);b.up(20);b.up(3)},play=()=>{b.dn(1);fine(75);b.setKey(1,0)},stop=()=>{b.dn(1);b.ms(80);b.up(1);b.ms(80)};
const rec=ms=>{const r=[];for(let i=0;i<ms;i++){fine(1);r.push({v:pwm()-lo,s:step()})}return r};
// 1: invoer: C, E, G, B met LFO (vast en na loslaten), de andere noten zonder
b.tap(2);
for(let i=0;i<8;i++){const k=[4,6,8,9,11,13,15,16][i];if(i%4==0){b.dn(k);SPEED(12);b.up(k)}else{b.tap(k);if(i%2==0)SPEED(12)}}
b.dn(4);b.up(4);b.tap(22); // extra noot en weer weg
ok(''+lf()=='8,8,8,8,0,0,0,0'&&''+dp()=='7,7,7,7,0,0,0,0','LFO van 16 steps op noot 1, 3, 5 en 7: '+lf()+' diepte '+dp());
b.tap(2);b.ms(60);const x=[...b.eeprom.slice(0x3400,0x3411)];ok(''+x=='8,8,8,8,0,0,0,0,7,7,7,7,0,0,0,0,'+0x5a,'opgeslagen met controle '+x);
// 2: afspelen: alleen de gekozen noten bewegen, op één doorlopende golf van 16 steps
midi(b);play();rec(100);{
 const r=rec(2600),w={};let n=0,prev=r[0].s;const seg=[];let cur=[];
 for(const y of r){if(y.s!=prev){seg.push({s:prev,r:cur});cur=[];prev=y.s}cur.push(y.v)}
 const full=seg.slice(1),L=full.reduce((a,y)=>a+y.r.length,0)/full.length;
 const mid=full.map(y=>({s:y.s,a:y.r.slice(8,-8)}));
 const on=mid.filter(y=>Math.max(...y.a)>3),off=mid.filter(y=>Math.max(...y.a)<=3);
 const par=new Set(on.map(y=>y.s%2));
 ok(par.size==1&&on.length>=mid.length/2-3,'LFO alleen om en om: '+on.length+' van '+mid.length+' steps');
 ok(mid.filter(y=>!par.has(y.s%2)).every(y=>y.a.every(v=>Math.abs(v)<2)),'noten zonder LFO: filter blijft op de knopstand');
 // de middens van alle LFO-steps moeten op één driehoek liggen
 let best=1e9;const pts=[];full.forEach((y,i)=>{if(par.has(y.s%2))pts.push([i+.5,y.r[y.r.length>>1]])});
 for(let ph=0;ph<16;ph+=.05){let e=0;for(const[i,v]of pts){const q=((i+ph)%16)/16,t=q<.5?2*q:2-2*q;e=Math.max(e,Math.abs(v-t*amp))}best=Math.min(best,e)}
 ok(best<amp*.06,'golf loopt door onder de noten zonder LFO, afwijking '+(100*best/amp).toFixed(1)+'%');
}
stop();ok(Math.abs(pwm()-lo)<2,'filter terug na stop');ok(!hang(midi(b)),'geen hangende noten');
// 3: meeluisteren: nieuwe noot of wijziging begint de golf niet opnieuw
b.tap(2);b.dn(4);SPEED(12);let t=0;while(pwm()-lo<amp*.5&&t++<3000)fine(1);const v0=pwm()-lo;b.setKey(23,1);fine(40);b.setKey(23,0);fine(20);const v1=pwm()-lo;
ok(v0>=amp*.5&&Math.abs(v1-v0)<amp*.12,`tie: golf loopt door, ${v0} -> ${v1}`);b.up(4);
b.dn(6);const z=rec(100);ok(z.every(y=>Math.abs(y.v)<2),'volgende noot zonder LFO: stil filter');b.up(6);
b.dn(8);SPEED(12);const v2=pwm()-lo;ok(v2>amp*.12,'LFO op een nieuwe noot valt midden in de golf in: '+v2);SPEED(4);ok(b.ms(30)||Math.abs(pwm()-lo)<2,'C = weer uit');
FN(19);b.up(8);ok((lf()[1]&15)==1,'FUNCTION + ACCENT tikken: volgende snelheid '+lf());
DEPTH(16);ok((dp()[1]&15)==13&&(lf()[1]&15)==1,'FUNCTION + TIME + hoge C: volle diepte, snelheid blijft '+dp());FN(20);ok((dp()[1]&15)==4,'tikken: volgende diepte '+dp());
b.tap(9);DEPTH(9);ok((lf()[1]>>4)==8&&(dp()[1]>>4)==6,'alleen diepte gekozen: 16 steps erbij '+lf());b.tap(2);
// 4: kopieren en plakken neemt de LFO mee
b.tap(9);b.tap(4);const want=''+lf();FN(12);b.tap(9);ok(''+lf()!=want,'ander patroon, andere LFO');FN(14);b.ms(60);ok(''+lf()==want&&want=='8,129,0,0,0,0,0,0','plakken: '+lf());
// 5: opslag van een oudere versie: LFO van het hele patroon wordt LFO op elke noot
const old=async rate=>{const e=Buffer.from(b.eeprom);e.fill(0xff,0x3200,0x3c00);e.fill(0,0x2800,0x2820);e[0x2814]=rate;e[0x2815]=0x5a^rate;e[0x2818]=0x5a;const c=await boot(undefined,{ee:e});return''+[...c.e.mem_read(0x20001ac0,8)]};
ok(await old(1)==''+Array(8).fill(0x88)&&await old(0)==''+Array(8).fill(0),'oud patroon met LFO houdt hem op elke noot, zonder blijft zonder');
finish(b);
