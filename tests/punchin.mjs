// Punch-in: DOWN of UP + toets buiten PITCH MODE werkt zolang de toets ingedrukt is
import fs from 'fs'; import {boot,midi,BASE} from './bord.mjs';
let f=0,n=0; const ok=(c,m)=>{n++;console.log((c?'ok   ':'FOUT ')+m);if(!c)f++};
const b=await boot('build/patched.bin',{ee:fs.readFileSync(BASE+'/traces/boot_eeprom.bin')});
const now=()=>b.insnTotal/168000,gate=()=>(b.gpio[1].octl>>>5)&1,F=()=>b.timers[0x40012c00].car!=6719,P=()=>b.timers[0x40000000].car!=16799,R=()=>!!(b.timers[0x40014400].ctl0&1);
let edges=[],lg=gate(),steps=[],ls=0;const gw=b.gpioChanged.bind(b);b.gpioChanged=i=>{gw(i);const g=gate();if(g!=lg){edges.push([now(),g]);lg=g}};
const fine=t=>{for(let i=0;i<t;i++){for(let j=0;j<20;j++)if(!b.runCycles(8400))throw new Error(b.lastError);const s=b.u32(0x20000420);if(s!=ls){steps.push([now(),s]);ls=s}}};
const dn=(k,t=40)=>{b.setKey(k,1);fine(t)},up=(k,t=40)=>{b.setKey(k,0);fine(t)},wait=c=>{let t=0;while(!c()&&t<300){fine(1);t++}return t};
const start=()=>{dn(1,110);up(1,1)},stop=()=>{dn(1,110);up(1,60)};
const hang=m=>{let a={},bad=0;for(const x of m){const[s,k]=x.split(' ');if(s=='90'){if(a[k])bad++;a[k]=1}if(s=='80'){if(!a[k])bad++;a[k]=0}}return bad||Object.values(a).some(Boolean)};
// C, D, E, rust, F van 2 steps, G, A met eigen subdivision 2 = 8 steps
b.tap(2);b.tap(4);b.tap(6);b.tap(8);b.tap(20);b.dn(9);b.tap(23);b.up(9);b.tap(11);b.tap(13);b.dn(18);b.tap(6);b.up(18);b.tap(2);
const pat=''+b.pat(),ee=''+b.eeprom,all=[];const mid=()=>{const m=midi(b);all.push(...m);return m};midi(b);start();fine(200);
// 1: DOWN: direct aan, direct uit
dn(17);b.setKey(8,1);let t=wait(F);ok(t<40,'DOWN + E: filtereffect aan na '+t+' ms');fine(300);ok(F(),'blijft aan zolang de toets vast is');b.setKey(8,0);t=wait(()=>!F());ok(t<40,'loslaten: uit na '+t+' ms, met DOWN nog vast');
b.setKey(7,1);t=wait(P);ok(t<40,'DOWN + D#: oscillatoreffect aan');up(17);fine(150);ok(P(),'DOWN loslaten mag, de toets telt');b.setKey(7,0);t=wait(()=>!P());ok(t<40,'en weer uit');
// 2: UP: subdivision, in de maat
const bar=()=>{fine(20);steps=[];edges=[];fine(1290);const o=[];for(let i=0;i+1<steps.length;i++){const[a,s]=steps[i],z=steps[i+1][0],e=edges.filter(x=>x[0]>=a-3&&x[0]<z-3);o[(s+7)%8]??={a,z,up:e.filter(x=>x[1]).map(x=>x[0]-a),e}}return o};
let x=bar();ok(x[0].up.length==1&&x[1].up.length==1&&x[6+0]!=null&&!x[3].up.length,'zonder punch-in: 1 aanslag per step, rust stil '+x.map(y=>y.up.length));const own=x.map(y=>y.up.length)+'';
dn(18);b.setKey(9,1);edges=[];fine(60);ok(edges.length>=3,'UP + F: herhalen begint meteen, '+edges.length+' wisselingen in 60 ms');
x=bar();ok([0,1,2,4,5,6,7].every(i=>Math.abs(x[i].up.length-8)<=1)&&!x[3].up.length,'8 per step op elke noot, rust blijft stil: '+x.map(y=>y.up.length));
{const w=(x[1].z-x[1].a)/8,off=x[1].up.map(u=>Math.abs(u/w-Math.round(u/w))*w);ok(Math.max(...off)<2,'gelijk met de step, grootste afwijking '+Math.max(...off).toFixed(1)+' ms')}
b.setKey(9,0);fine(45);x=bar();ok(''+x.map(y=>y.up.length)==own,'loslaten: weer het eigen patroon '+x.map(y=>y.up.length));
// begint het midden in een step, dan toch in de maat
b.setKey(9,1);fine(40);{const m=[];steps=[];edges=[];fine(260);const s0=steps[0][0],w=(steps[1][0]-s0)/8;for(const e of edges)if(e[1]&&e[0]<s0)m.push(Math.abs((s0-e[0])/w-Math.round((s0-e[0])/w))*w);ok(m.every(v=>v<2.5),'ook in de lopende step in de maat '+m.map(v=>v.toFixed(1)))}b.setKey(9,0);fine(40);
// 3: UP: ringmodulatie, samen met DOWN, en een toets zonder functie
b.setKey(11,1);t=wait(R);ok(t<130,'UP + G: ringmodulatie na '+t+' ms');b.setKey(18,0);fine(40);dn(17);b.setKey(8,1);t=wait(F);x=bar();ok(F()&&!x[3].up.length&&x[1].up.length>=12,'UP- en DOWN-effect samen, rust stil: '+x.map(y=>y.up.length));b.setKey(8,0);b.setKey(17,0);b.setKey(11,0);fine(45);ok(!F()&&!R(),'alles uit na loslaten');
dn(18);b.setKey(5,1);x=bar();ok(''+x.map(y=>y.up.length)==own,'UP + C# doet niets '+x.map(y=>y.up.length));b.setKey(5,0);
// 4: stop en start met de toets vast
b.setKey(16,1);fine(200);b.setKey(18,0);mid();stop();edges=[];fine(80);ok(!gate()&&!edges.length&&!R(),'stop met de toets vast: stil');start();fine(20);ok(wait(R)<130,'START met de toets vast: werkt vanaf het begin');b.setKey(16,0);t=wait(()=>!R());ok(t<40,'loslaten: uit');fine(300);
// 5: opnieuw en opnieuw indrukken
dn(18);for(const k of [9,12,4,16,6,11,8,10])for(const d of [37,61]){b.setKey(k,1);fine(d);b.setKey(k,0);fine(98-d)}up(18);fine(300);x=bar();ok(''+x.map(y=>y.up.length)==own&&!R(),'na snel wisselen weer normaal '+x.map(y=>y.up.length));
stop();mid();edges=[];fine(60);ok(!gate()&&!edges.length,'stil na stop');ok(!hang(all),'geen hangende noten in '+all.length+' berichten');
ok(b.r8(0x20000364)==0&&''+b.pat()==pat&&''+b.eeprom==ee,'patroon en geheugen ongewijzigd');
let low=0;for(let a=0x20001620;a<0x20001a20;a+=4)if(b.u32(a)){low=a;break} ok(low-0x20001620>200,'stackruimte over: '+(low-0x20001620));
console.log(n,'controles',f,'fouten');process.exit(f?1:0);
