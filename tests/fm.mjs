// FM: UP + A#, B en hoge C laten de toonhoogte op 1, 2 en 3 keer de noot op en neer gaan; diepte met FUNCTION + TIME
import {boot,midi,hang,ok,finish} from './bord.mjs';
const b=await boot(),{fine}=b;
const T=()=>b.timers[0x40014400],P=()=>b.timers[0x40000000],cv=()=>P().chcv[0],gate=()=>b.gpio[1].octl>>>5&1,on=()=>!!(T().ctl0&1),hz=()=>168e6/((T().psc+1)*(T().car+1))/2;
const F0=b.timers[0x40012c00],lo=F0.chcv[0];
const rec=ms=>{const r=[];for(let i=0;i<ms*20;i++){if(!b.runCycles(b.U20))throw new Error(b.lastError);r.push([cv(),gate()])}return r};b.U20=8400;
const DEPTH=k=>{b.dn(3);b.dn(20);b.tap(k);b.up(20);b.up(3)},UP=k=>{b.dn(18);b.tap(k);b.up(18)};
const sum=r=>{const v=r.map(x=>x[0]),a=Math.min(...v),z=Math.max(...v);let n=0;for(let i=1;i<v.length;i++)if(v[i]>v[i-1]+50)n++;return{a,z,n,hz:n*20000/v.length,open:r.every(x=>x[1])}};
// 1: elke verhouding, lage C = 65,406 Hz, stand 6120
b.tap(2);b.dn(4);const base=cv();
for(const[k,x]of[[14,1],[15,2],[16,3]]){UP(k);const s=sum(rec(200));ok(on()&&Math.abs(hz()-65.406*x)<.05*x&&Math.abs(s.hz-65.406*x)<6&&s.a+s.z==2*base&&s.open,`${x}x: ${s.hz} Hz, ${s.a}..${s.z} rond ${base}, gate blijft open`)}
// 2: diepte per noot, zonder dat de LFO op het filter aangaat
let w=[];for(const k of [5,7,10,16]){DEPTH(k);const s=sum(rec(60));w.push((s.z-s.a)/2/255)}
ok(''+w=='4,8,14,22','diepte C#, D#, F#, hoge C: '+w+' halve tonen');ok(b.r8(0x20001ac0)==0&&Math.abs(F0.chcv[0]-lo)<2,'filter blijft stil');
b.dn(17);b.dn(18);b.up(18);b.up(17);const v=sum(rec(200));ok(v.z>base+22*255&&v.z<=base+22*255+130&&v.a<base-22*255,'vibrato erbij: '+v.a+'..'+v.z);b.dn(17);b.dn(18);b.up(18);b.up(17);
UP(4);ok(!on()&&cv()==base,'C = uit, toonhoogte precies terug');UP(15);DEPTH(12);b.up(4);
// 3: patroon: C FM + tie, E gewoon, rust, G FM + slide naar A gewoon
b.dn(8);b.up(8);b.tap(20);b.dn(11);UP(14);b.tap(21);b.up(11);b.dn(13);b.up(13);
b.dn(4);b.tap(23);UP(16);b.up(4);b.tap(2);b.ms(60);ok([...b.eeprom.slice(0x2808-8,0x2808)].some(x=>x),'opgeslagen');
console.log('patroon',''+b.pat(),'sub',''+b.e.mem_read(0x20001aa0,8));
midi(b);b.dn(1);fine(75);b.setKey(1,0);fine(60);const step=()=>b.u32(0x20000420);let prev=step(),seg=[],cur=[];const m=[];
for(let i=0;i<1900;i++){cur.push(...rec(1));if(i%400==0)m.push(...midi(b));const s=step();if(s!=prev){seg.push([prev,cur]);cur=[];prev=s}}
const st=seg.slice(1,9).map(([s,r])=>({s,...sum(r.slice(60,Math.floor(r.length*.8))),end:r.at(-20)[1]}));for(const x of st)console.log(JSON.stringify(x));
const fmOn=st.filter(x=>x.z-x.a>300),plain=st.filter(x=>x.z-x.a<=300);
ok(fmOn.length>=3&&plain.length>=3&&fmOn.every(x=>Math.abs((x.a+x.z)/2/255-Math.round((x.a+x.z)/2/255))<.02),'FM-noten bewegen rond hun eigen toon');
ok(plain.every(x=>x.a==x.z&&x.a%255==0),'noten zonder FM staan stil op hun toon');
b.dn(1);b.ms(80);b.up(1);b.ms(80);ok(!on()&&!gate()&&cv()%255==0,'stop: timer uit, dicht, toon terug');
m.push(...midi(b));ok(m.length>8&&!hang(m),'geen hangende noten');
// 4: live onder UP: B en hoge C, en de FM verdwijnt bij loslaten
b.tap(9);b.dn(1);fine(75);b.setKey(1,0);fine(100);b.dn(18);b.dn(16);let any=false;for(let i=0;i<400;i++){fine(1);any||=on()}ok(any,'live UP + hoge C');b.up(16);b.up(18);fine(60);ok(!on(),'los: weg');b.dn(1);b.ms(80);b.up(1);
finish(b);
