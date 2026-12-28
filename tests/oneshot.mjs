// Zwarte toetsen: eenmalige hits op de volgende nieuwe noot, wit blijft momentaan.
import {boot,midi,hang,ok,finish} from './bord.mjs';
const b=await boot(), {fine}=b;
const now=()=>b.insnTotal/168000,step=()=>b.u32(0x20000420);
const gate=()=>b.gpio[1].octl>>>5&1, ring=()=>!!(b.timers[0x40014400].ctl0&1);
const pwm=()=>b.timers[0x40012c00].chcv[0], cv=()=>b.timers[0x40000000].chcv[0];
const lo=pwm(),edges=[];let lg=gate();
const gw=b.gpioChanged.bind(b);b.gpioChanged=i=>{gw(i);const g=gate();if(g!=lg){edges.push([now(),g]);lg=g}};
const boundary=(sample=()=>{})=>{const s=step();for(let i=0;i<1000;i++){sample();fine(1);if(step()!=s){sample();return now()}}throw Error('geen volgende step')};
const start=()=>{b.dn(1);fine(75);b.setKey(1,0);fine(20)},stop=()=>{b.dn(1);b.ms(80);b.up(1);fine(60)};
const ups=(a,z)=>edges.filter(x=>x[1]&&x[0]>=a-3&&x[0]<z-3).map(x=>x[0]);
const snap=()=>({p:pwm(),c:cv(),r:ring()});
const take=(a,r=[])=>{const z=boundary(()=>r.push(snap()));return {a,z,r,on:ups(a,z)}};
// Alle steps zijn korte C's, dus iedere volgende step is een nieuwe noot.
b.tap(2);for(let i=0;i<4;i++)b.tap(4);b.tap(2);const pat=''+b.pat(),ee=''+b.eeprom;
midi(b);start();b.dn(18);
function shot(k,hold=false){
 boundary();
 b.setKey(k,1);fine(30);
 if(!hold)b.setKey(k,0);
 const first=[];const a=take(boundary(()=>first.push(snap())),first),z=take(a.z);
 if(hold)b.setKey(k,0);
 fine(25);
 return [a,z];
}
let [a,z]=shot(5);
ok(a.r.some(x=>x.p>=0x1a3f)&&a.on.length==1&&z.r.every(x=>Math.abs(x.p-lo)<2),'C# filter snap eenmalig, zonder extra taps');
[a,z]=shot(7,true);
ok(a.on.length==3&&z.on.length==1,'D# triplet precies eenmaal, ook bij vasthouden '+a.on.length+'/'+z.on.length);
if(a.on.length==3){
 const widths=a.on.map(on=>edges.find(x=>!x[1]&&x[0]>on)?.[0]-on);
 const want=(a.z-a.a)/12;
 ok(widths.every(w=>Math.abs(w-want)<2.0),'triplet gate ongeveer 25% '+widths.map(x=>x.toFixed(1))+' ms, doel '+want.toFixed(1));
}else ok(false,'geen drie gates voor meting');
[a,z]=shot(10);
const gaps=a.on.slice(1).map((x,i)=>x-a.on[i]),unit=(a.z-a.a)/12;
ok(a.on.length==6&&[4,3,2,1,1].every((n,i)=>Math.abs(gaps[i]-n*unit)<2.5)&&z.on.length==1,'F# burst 6 taps versnellen in een step '+gaps.map(x=>x.toFixed(1)));
[a,z]=shot(12);
ok(a.r.some(x=>x.r)&&a.r.some(x=>x.p>=0x1a3f)&&!z.r.some(x=>x.r),'G# harmonic punch stopt na een step');
[a,z]=shot(14);
ok(a.r.some(x=>x.r)&&a.r.some(x=>x.p>=0x1a3f)&&a.r.some(x=>x.c>8000)&&!z.r.some(x=>x.r),'A# octave dive + filter snap + ring, daarna normaal');
// Wit blijft onder de one-shot actief. Geen extra patroondata, geen hangende MIDI-noten.
b.setKey(6,1);fine(35);
[a,z]=shot(10);
ok(a.on.length==6&&z.on.length==2,'held D (2 taps) herstelt na F# (6 taps) '+a.on.length+'/'+z.on.length);
b.setKey(6,0);b.setKey(18,0);fine(35);
// Samen met een effect onder STEP: de toonhoogte valt terug en het effect loopt door.
b.setKey(17,1);fine(30);b.setKey(8,1);fine(30);b.setKey(17,0);fine(30);b.dn(18);[a,z]=shot(14);
{const T1=b.timers[0x40000000],T0=b.timers[0x40012c00];ok(T1.car!=16799&&Math.abs(T1.chcv[0]*16800/(T1.car+1)-6120)<8&&!ring(),'Acid Dive met STEP + E: effect blijft, toon zuiver terug');
b.setKey(8,0);b.setKey(18,0);fine(45);ok(T1.car==16799&&T1.chcv[0]==6120&&T0.car==6719&&Math.abs(pwm()-lo)<2,'daarna alles normaal');}
stop();ok(!gate()&&!ring(),'stop is stil');
ok(!hang(midi(b)),'alle MIDI-noten afgesloten');
ok(''+b.pat()==pat&&''+b.eeprom==ee,'pattern en EEPROM onveranderd');
// Rust / tie: hit wacht op een nieuwe noot, niet op een doorlopende tie.
b.tap(2);b.dn(4);b.tap(23);b.up(4);b.tap(20);b.tap(6);b.tap(2);
midi(b);start();b.dn(18);
boundary();for(let i=0;step()!=2&&i<8;i++)boundary();
ok(step()==2,'op de tie uitgelijnd');
b.setKey(7,1);fine(25);b.setKey(7,0);
const e1=boundary(),e2=boundary(),e3=boundary();
ok(ups(e1,e2).length==0,'rust blijft stil bij wachtende hit');
ok(ups(e2,e3).length==3,'hit speelt bij eerstvolgende nieuwe noot');
b.setKey(18,0);stop();ok(!hang(midi(b))&&!gate(),'geen hangende noot na tie/rust');finish(b);
