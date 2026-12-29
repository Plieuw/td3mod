import {boot,ok,finish} from './bord.mjs';
const b=await boot(process.argv[2]);
// Playback keyboard LEDs: discrete pitch, tie, rest, high C and momentary FX priority.
b.tap(2);b.tap(8);b.dn(11);b.tap(23);b.up(11);b.tap(20);b.tap(16);b.tap(6);b.tap(2);
const km=0x7ffc00, keys=()=>b.ledWord&km, ramKeys=()=>b.u32(0x20000398)&km;
// Stock's pattern-selection LEDs can blink. Observe its ordinary stopped
// display over a full blink period, before imposing any playback overlay.
const stock=new Set();
for(let i=0;i<55;i++){b.ms(20);stock.add(keys());}
console.log('stock stopped keyboard:',[...stock].map(x=>x.toString(16)));
const ledOf=k=>0x400000>>(k-4), wanted=[ledOf(8),ledOf(11),ledOf(11),0,ledOf(16),ledOf(6)];
const active=()=>((b.u32(0x20000420)+5)%6);
b.dn(1);b.ms(80);b.up(1);let prev=-1,age=0;const found=Array.from({length:6},()=>new Set()), ram=Array.from({length:6},()=>new Set());
// Stock LED refresh is 20 ms; allow 30 ms after each sequencer advance.
// Check the physically latched LEDs as well as RAM, not just the transient overlay.
for(let i=0;i<240;i++){b.ms(5);const p=active();if(p!=prev){prev=p;age=0}if(++age>=6){found[p].add(keys());ram[p].add(ramKeys())}}
const matches=a=>a.every((v,i)=>v.size==1&&v.has(wanted[i]));
const report=a=>JSON.stringify(a.map(v=>[...v].map(x=>x.toString(16))));
ok(matches(found),'PLAY latched LEDs show notes, ties and rests '+report(found));
ok(matches(ram),'PLAY RAM LEDs show notes, ties and rests '+report(ram));
b.dn(18);b.dn(9);b.ms(60);ok(keys()==ledOf(9),'held UP FX overrides pitch LED');b.up(9);b.up(18);
{const p=active();for(let i=0;i<200&&active()==p;i++)b.ms(5);b.ms(30);ok(keys()==wanted[active()],'normal note LED returns after FX release')}
b.dn(1);b.ms(80);b.up(1);b.ms(35);
const stopped=[], stoppedRam=[];
for(let i=0;i<6;i++){b.ms(20);stopped.push(keys());stoppedRam.push(ramKeys())}
const playing=b.u32(0x20000428), overlay=b.r8(0x20001a20)>1;
ok(!playing&&!overlay&&stopped.every(k=>stock.has(k))&&stoppedRam.every(k=>stock.has(k)),
    'STOP restores stock keyboard LEDs '+JSON.stringify({playing,overlay,stock:[...stock].map(x=>x.toString(16)),latched:stopped.map(x=>x.toString(16)),ram:stoppedRam.map(x=>x.toString(16))}));
finish();
