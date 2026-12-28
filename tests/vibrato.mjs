// Vibrato per noot: DOWN en UP samen in PITCH MODE, een golf per step
import fs from 'fs'; import {boot,midi,BASE} from './bord.mjs';
let f=0,n=0; const ok=(c,m)=>{n++;console.log((c?'ok   ':'FOUT ')+m);if(!c)f++};
const b=await boot('build/patched.bin',{ee:fs.readFileSync(BASE+'/traces/boot_eeprom.bin')});
const fine=t=>{for(let i=0;i<t*20;i++)if(!b.runCycles(8400))throw new Error(b.lastError)};
const dn=(k,t=25)=>{b.setKey(k,1);fine(t)},up=(k,t=25)=>{b.setKey(k,0);fine(t)},tap=k=>{dn(k);up(k)},both=()=>{dn(17);dn(18);up(18);up(17)};
const P=()=>b.timers[0x40000000],cv=()=>P().chcv[0]/(P().car+1)*16800,T=()=>b.timers[0x40002000],step=()=>(T().psc+1)*(T().car+1)*6/168000;
const CV=k=>6120+255*(k-24); // 255 per halve toon
const rec=ms=>{const r=[];for(let i=0;i<ms;i++){fine(1);r.push(cv())}return r},mm=r=>[Math.min(...r),Math.max(...r)].map(x=>Math.round(x));
const vib=()=>[...b.e.mem_read(0x20001a66,2)].reduce((a,x,i)=>a|x<<8*i,0);
const quiet=()=>fine(200);
tap(2);dn(8);const base=cv();fine(60);ok(cv()==base,'zonder vibrato staat de toonhoogte stil '+base);both();
const d=step(),r=rec(Math.round(4*d)),[lo,hi]=mm(r);ok(Math.abs(hi-base-128)<8&&Math.abs(base-lo-128)<8,`kwarttoon omhoog en omlaag: ${lo-base} ${hi-base}`);
{const z=[];for(let i=1;i<r.length;i++)if(r[i-1]<base&&r[i]>=base)z.push(i);const per=(z[z.length-1]-z[0])/(z.length-1);ok(Math.abs(per-d)<2,`een golf per step: ${per.toFixed(1)} ms bij een step van ${d.toFixed(1)} ms`)}
ok((b.u32(0x20000398)&0x300)==0x300,'lampjes UP en DOWN aan');up(8);quiet();ok(b.pat()[1]==28&&vib()==1,'octaaf ongewijzigd, vibrato opgeslagen '+vib());ok(cv()==base,'toonhoogte terug na uitklinken');
dn(9);b.setKey(17,1);b.setKey(18,1);fine(30);b.setKey(17,0);b.setKey(18,0);fine(30);up(9);quiet();ok(vib()==3&&b.pat()[2]==29,'ook precies tegelijk ingedrukt '+vib());
dn(4);tap(18);up(4);quiet();ok(b.pat()[3]==36&&vib()==3,'UP alleen blijft octaaf');
dn(6);both();both();up(6);quiet();ok(vib()==3,'nog eens = uit');both();quiet();ok(vib()==11,'na loslaten: op de laatste noot '+vib());
tap(20);dn(11);dn(17);tap(7);up(17);both();{const q=mm(rec(300));ok(P().car!=16799&&q[1]-q[0]>200&&Math.abs((q[0]+q[1])/2-CV(31))<30,'samen met oscillatoreffect, midden blijft zuiver '+q)}up(11);quiet();ok(P().car==16799,'timer normaal');
tap(2);const pat=''+b.pat();ok((b.eeprom[0x2816]|b.eeprom[0x2817]<<8)==vib()&&(b.eeprom[0x2814]&0xf0)==(()=>{const x=[...b.eeprom.slice(0x2816,0x2820)].reduce((a,x)=>a^x,0x5a);return((x^x<<4)|0x80)&0xf0})()&&b.eeprom[0x2815]==(0x5a^[...b.eeprom.slice(0x2800,0x2815)].reduce((a,x)=>a^x,0)),'in de EEPROM met eigen controle');
const want=vib();tap(6);fine(60);ok(vib()==0,'ander patroon zonder');tap(4);fine(60);ok(vib()==want,'terug geladen '+vib());
// afspelen: E v, F v, C hoog, D v, rust, G v + osc
midi(b);dn(1,110);b.setKey(1,0);const seen={};const len=b.pat()[0x32];let ls=-1,k=0;for(let i=0;i<1700;i++){fine(1);const s=(b.u32(0x20000420)+len-1)%len;if(s!=ls){ls=s;k=0}if(++k>3&&k<d-3)(seen[s]??=[]).push(cv())}
const w=[0,1,2,3].map(s=>{const[a,z]=mm(seen[s]);return[a-CV([28,29,36,26][s]),z-CV([28,29,36,26][s])]});console.log('uitslag per step',JSON.stringify(w));
ok([0,1,3].every(i=>w[i][0]<-110&&w[i][1]>110&&w[i][0]>-136&&w[i][1]<136)&&w[2].every(x=>Math.abs(x)<2),'alleen de gekozen noten, zuiver rond de noot');
// punch-in midden in een vibrato mag de noot niet ontstemmen
dn(17);for(let i=0;i<14;i++){b.setKey(7,1);fine(31);b.setKey(7,0);fine(40)}up(17);{const g={};ls=-1;k=0;for(let i=0;i<900;i++){fine(1);const s=(b.u32(0x20000420)+len-1)%len;if(s!=ls){ls=s;k=0}if(++k>3&&k<d-3)(g[s]??=[]).push(cv())}ok([0,1,3].every(s=>!g[s]||mm(g[s]).every((x,i)=>Math.abs(x-CV([28,29,36,26][s])-(i?128:-128))<20)),'na punch-in nog zuiver')}
dn(17);b.setKey(7,1);fine(400);b.setKey(7,0);b.setKey(17,0);
dn(1,110);up(1,80);ok(P().car==16799&&(cv()-6120)%255==0,'na stop op een zuivere toon '+cv());ok(''+b.pat()==pat,'patroon ongewijzigd');
// opslag van een oudere versie: rest blijft geldig, vibrato leeg
b.tap(6);b.ms(60);b.eeprom[0x2816]=b.eeprom[0x2817]=b.eeprom[0x2818]=0xff;b.tap(4);b.ms(60);ok(vib()==0&&[...b.e.mem_read(0x20001a58,8)].some(x=>x),'oud patroon: effecten blijven, geen vibrato');
let low=0;for(let a=0x20001620;a<0x20001a20;a+=4)if(b.u32(a)){low=a;break} ok(low-0x20001620>200,'stackruimte over: '+(low-0x20001620));
console.log(n,'controles',f,'fouten');process.exit(f?1:0);
