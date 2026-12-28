// Punch (ACCENT / SLIDE inhouden) samen met de punch-in FX (DOWN / UP + toets), tijdens het afspelen
import fs from 'fs'; import {boot,midi,BASE} from './bord.mjs';
let f=0,n=0; const ok=(c,m)=>{n++;console.log((c?'ok   ':'FOUT ')+m);if(!c)f++};
const b=await boot('build/patched.bin',{ee:fs.readFileSync(BASE+'/traces/boot_eeprom.bin')});
const T0=b.timers[0x40012c00],T1=b.timers[0x40000000],pin=(p,k)=>b.gpio[p].octl>>>k&1,ring=()=>!!(b.timers[0x40014400].ctl0&1);
const F=()=>T0.car!=6719,P=()=>T1.car!=16799,cvn=()=>Math.round((T1.chcv[0]*16800/(T1.car+1)-6120)/255)+24,lo=T0.chcv[0];
const rec=ms=>{const r=[];for(let i=0;i<ms*20;i++){if(!b.runCycles(8400))throw new Error(b.lastError);if(i&1)r.push({open:T0.chcv[0]>=Math.min(T0.car,0x1a3f),acc:!pin(1,3),gate:pin(1,5),cv:cvn()})}return r};
const dn=k=>{b.setKey(k,1);rec(45)},up=k=>{b.setKey(k,0);rec(45)};
const ups=r=>r.filter((x,i)=>i&&x.gate&&!r[i-1].gate).length,has=(r,c)=>r.filter(c).length/10;
const sec=()=>b.r8(0x20000365);
b.tap(2);for(const k of [4,6,8,9])b.tap(k);b.tap(2);b.ms(60);
const pat=''+b.pat(),ee=''+b.eeprom,s0=sec();midi(b);
const clean=m=>{const r=rec(400);ok(!F()&&!P()&&!ring()&&!has(r,x=>x.open)&&!has(r,x=>x.acc)&&r.every(x=>[24,26,28,29].includes(x.cv)||x.cv==r[0].cv)&&ups(r)<=4&&Math.abs(T0.chcv[0]-lo)<2&&sec()==s0,m)};
b.setKey(1,1);rec(110);b.setKey(1,0);rec(150);clean('zonder knoppen: gewoon patroon');
// ACCENT eerst, dan DOWN + E: filtereffect
dn(19);rec(100);dn(17);dn(8);let r=rec(400);ok(F()&&has(r,x=>x.acc)>20,'ACCENT + (DOWN + E): filtereffect en punch samen, accent '+has(r,x=>x.acc)+' ms');
up(8);up(17);r=rec(300);ok(!F()&&has(r,x=>x.open)>3&&has(r,x=>x.acc)>10,'DOWN los: effect weg, punch blijft');up(19);clean('ACCENT los: alles weer gewoon');
// DOWN eerst, dan SLIDE: oscillatoreffect met octaafval
dn(17);dn(7);dn(21);rec(100);r=rec(400);const oc=new Set(r.map(x=>x.cv));ok(P()&&[36,38,40,41].some(x=>oc.has(x))&&[24,26,28,29].some(x=>oc.has(x)),'(DOWN + D#) + SLIDE: octaafval klopt met het oscillatoreffect '+[...oc]);
up(21);r=rec(300);ok(P()&&r.every(x=>x.cv<30),'SLIDE los: effect blijft, val weg');up(7);up(17);clean('DOWN los: alles weer gewoon');
// UP + F: herhalingen
dn(19);rec(100);dn(18);dn(9);rec(100);r=rec(500);ok(ups(r)>12&&has(r,x=>x.open)>3,'ACCENT + (UP + F): herhalingen met klik, '+ups(r)+' aanslagen');up(19);r=rec(300);ok(ups(r)>7&&!has(r,x=>x.open),'ACCENT los: herhalingen blijven');up(9);up(18);clean('UP los: alles weer gewoon');
// UP + G: ringmodulatie
dn(21);dn(19);rec(100);dn(18);dn(11);r=rec(300);r=rec(400);ok(ups(r)>20&&has(r,x=>x.open)>3&&r.some(x=>x.cv>=36),'ACCENT + SLIDE + (UP + G): ringmodulatie met punch');up(18);up(11);up(19);up(21);clean('alles los: weer gewoon');
// stop met alles vast
dn(19);dn(17);dn(8);rec(100);b.setKey(1,1);rec(110);b.setKey(1,0);rec(80);r=rec(60);ok(r.every(x=>!x.gate&&!x.acc&&!x.open),'stop met knoppen vast: stil');up(8);up(17);up(19);rec(60);ok(!F()&&!P()&&!ring()&&Math.abs(T0.chcv[0]-lo)<2,'filter en toonhoogte terug');
b.ms(400);ok(sec()==s0&&''+b.pat()==pat&&''+b.eeprom==ee,'sectie, patroon en opslag onveranderd');
let a={},bad=0;for(const x of midi(b)){const[s,k]=x.split(' ');if(s=='90'){if(a[k])bad++;a[k]=1}if(s=='80'){if(!a[k])bad++;a[k]=0}}ok(!bad&&!Object.values(a).some(Boolean),'MIDI: niets hangt');
console.log(n,'controles',f,'fouten');process.exit(f?1:0);
