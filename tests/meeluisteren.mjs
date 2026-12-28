// Meeluisteren in PITCH MODE: elke invoer klinkt, op het huidige tempo; een rust is stil
import fs from 'fs'; import {boot,midi,BASE} from './bord.mjs';
let f=0,n=0; const ok=(c,m)=>{n++;console.log((c?'ok   ':'FOUT ')+m);if(!c)f++};
const b=await boot('build/patched.bin',{ee:fs.readFileSync(BASE+'/traces/boot_eeprom.bin')});
const fine=t=>{for(let i=0;i<t*20;i++)if(!b.runCycles(8400))throw new Error(b.lastError)},gate=()=>(b.gpio[1].octl>>>5)&1;
const T=()=>b.timers[0x40002000],step=()=>(T().psc+1)*(T().car+1)*6/168000;
const dn=(k,t=25)=>{b.setKey(k,1);fine(t)},up=(k,t=25)=>{b.setKey(k,0);fine(t)},tap=k=>{dn(k);up(k)};
const len=(max=1500)=>{let t=0;while(b.u32(0x200004dc)&&t<max){fine(1);t++}return t};      // tot de note off
const ons=()=>midi(b).filter(x=>x.startsWith('90')).map(x=>x.split(' ')[1]);
tap(2);
for(const adc of [1960,1100]){b.adcChannels[0]=adc;fine(150);const d=step();midi(b);dn(4,25);b.setKey(4,0);const t=25+len();ok(Math.abs(t-d/2-12)<8 /* 12 ms: toetsherkenning */,`tempo: step ${d.toFixed(0)} ms, korte tik klinkt ${t} ms (halve step)`);
 fine(20);dn(6,25);b.setKey(20,1);fine(25);b.setKey(20,0);fine(25);b.setKey(23,1);fine(25);b.setKey(23,0);b.setKey(6,0);const u=25+len(3000);ok(Math.abs(u-2.5*d)<20,`noot van 3 steps klinkt ${u} ms (2,5 step)`);ok(ons().length==4,'de tie laat de noot opnieuw horen');fine(20)}
b.adcChannels[0]=1960;fine(150);const d=step();
midi(b);dn(8,300);ok(gate(),'vasthouden blijft klinken');b.setKey(8,0);ok(len()<15,'lang vastgehouden: stopt bij loslaten');
fine(20);midi(b);dn(8);tap(21);ok(ons().join()=='28,28','SLIDE laat de noot horen');tap(19);ok(ons().join()=='28','ACCENT ook');up(8);len();
midi(b);let pos=b.pat()[0x32];tap(20);fine(60);ok(!ons().length&&!gate()&&b.pat()[0x32]==pos+1,'rust met TIME MODE is stil');tap(23);fine(60);ok(!ons().length&&!gate()&&b.pat()[0x32]==pos+2,'rust met WRITE/NEXT is stil');
tap(22);ok(!ons().length,'BACK naar een rust: stil');tap(22);ok(ons().join()=='28','BACK naar een noot: die noot klinkt');len();
b.setKey(9,1);fine(20);b.setKey(9,0);fine(12);b.setKey(23,1);fine(20);ok(!gate()&&!b.u32(0x200004dc),'een rust kapt een doorklinkende noot af');b.setKey(23,0);fine(30);
midi(b);dn(4);b.setKey(4,0);fine(12);dn(8);b.setKey(8,0);len();ok(ons().join()=='24,28','snel achter elkaar: beide noten');fine(30);
midi(b);dn(20,450);const o=ons();up(20);ok(o.join()=='28','TIME lang (slide): laatste noot klinkt '+o);len();
dn(18);dn(11);b.setKey(11,0);b.setKey(18,0);const rt=25+len();ok(Math.abs(rt-d)<20&&!(b.timers[0x40014400].ctl0&1),`ringmodulatie op de laatste noot klinkt een hele step: ${rt} ms`);
dn(6);b.setKey(6,0);fine(10);dn(2);up(2);fine(40);ok(b.r8(0x20000364)==0&&!gate()&&!b.u32(0x200004dc),'PITCH MODE verlaten: meteen stil');
ok(!(b.timers[0x40014400].ctl0&1)&&b.timers[0x40012c00].car==6719,'timers normaal');
console.log(n,'controles',f,'fouten');process.exit(f?1:0);
