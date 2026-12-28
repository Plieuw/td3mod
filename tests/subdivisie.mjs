// Subdivisions per step: invoer, opslag, gate-herhaling, MIDI en grenzen
import {boot,midi,hang,ok,finish} from './bord.mjs';
const b=await boot();
// fijne stappen: de emulator telt anders tikken van de 100 us-klok niet mee
b.ms=b.fine;
const sub=()=>[...b.e.mem_read(0x20001aa0,8)].flatMap(x=>[x&15,x>>4]), gate=()=>(b.gpio[1].octl>>>5)&1;
// gate op 100 us volgen via schrijfacties
let edges=[]; const gw=b.gpioChanged.bind(b); let lg=gate(); b.gpioChanged=i=>{gw(i);const g=gate();if(g!=lg){edges.push([b.insnTotal,g]);lg=g}};
midi(b); b.tap(2); b.dn(4); b.dn(18); b.setKey(18,0);
// De originele firmware wist het UP-bit af en toe tussen twee toetsscans.
let leds=0;
for(let ms=0;ms<35;ms++){b.ms(1);leds|=b.u32(0x20000398)}
ok(leds&0x100,'UP-bit gezet na loslaten');
b.up(4); ok(b.pat()[1]==36,'UP tikken = octaaf hoger '+b.pat()[1]);
b.dn(8); b.dn(18); b.dn(9); b.ms(60); b.up(9); b.up(18); b.up(8); ok(b.pat()[2]==28&&sub()[1]==4,'noot vast: UP + F = 8, geen octaaf '+b.pat()[2]+' '+sub()[1]);
b.tap(11); b.dn(18); b.tap(7); b.up(18); ok(sub()[2]==2&&b.pat()[0x32]==3,'noot los: UP + D# = 3');
b.dn(18); b.tap(5); b.up(18); ok(sub()[2]==2&&b.pat()[0x32]==3,'C# doet niets');
b.tap(13); b.dn(18); edges=[]; b.dn(16); b.ms(200); ok(edges.length>100,'ringmodulatie hoorbaar bij kiezen: '+edges.length+' wisselingen'); b.up(16); b.up(18); ok(sub()[3]==11&&!gate(),'hoge C = ringmodulatie');
b.tap(2); const want=''+sub(); ok(b.eeprom[0x2815]==(0x5a^[...b.eeprom.slice(0x2800,0x2815)].reduce((a,x)=>a^x,0)),'opgeslagen met controle');
b.tap(6); ok(sub().every(x=>!x),'ander patroon zonder subdivisions'); b.tap(4); ok(''+sub()==want,'terug geladen');
midi(b); edges=[]; b.dn(1);b.ms(60);b.up(1);b.ms(1300);
const on=edges.filter(e=>e[1]).map(e=>e[0]); const m=midi(b), cnt=(k)=>m.filter(x=>x.startsWith('90 '+k)).length;
const gaps=on.slice(1).map((x,i)=>(x-on[i])/168000).map(x=>+x.toFixed(1)); console.log('afstanden ms',gaps.slice(0,16).join(' '));
const st=gaps[0]*6/5; /* de eerste step is een kloktik korter */ const s=on.slice(1,10); ok(Math.abs((s[8]-s[0])/168000-st)<1.5,'8 herhalingen passen precies in 1 step'); 
const s3=on.slice(9,13); ok(Math.abs((s3[3]-s3[0])/168000-st)<1.5,'3 herhalingen passen precies in 1 step');
const tail=on.filter(x=>x>=on[12]&&x<on[12]+st*168000*0.999); ok(Math.abs(tail.length-1320*st*.875/1000)<=4,'hoge C: 12x de noot, tot het laatste achtste van de step: '+tail.length);
console.log(m.slice(0,30).join(' | ')); const loops=cnt('30'); ok(Math.abs(cnt('28')-8*loops)<=8&&Math.abs(cnt('2b')-3*loops)<=3,'MIDI herhaalt mee: '+[loops,cnt('28'),cnt('2b')]); ok(cnt('2d')<=loops&&cnt('2d')>0,'ringmodulatie gaat als een noot naar MIDI: '+cnt('2d'));
b.dn(1);b.ms(60);b.up(1);b.ms(100);
ok(!hang([...m,...midi(b)]),'elke noot aan heeft een noot uit');
ok(!gate(),'stop sluit de gate'); edges=[];b.ms(100);ok(!edges.length,'stil na stop');
// slide + legato met subdivisions
b.tap(2);b.tap(4);b.dn(18);b.tap(8);b.up(18);b.dn(20);b.ms(430);b.up(20);b.dn(8);b.tap(23);b.up(8);b.dn(18);b.tap(8);b.up(18);b.tap(9);b.tap(2);midi(b);b.dn(1);b.ms(60);b.up(1);b.ms(1500);b.dn(1);b.ms(60);b.up(1);b.ms(60);
ok(!hang(midi(b)),'slide en lange noot: geen hangende noten');
b.tap(2);b.tap(4);b.dn(18);b.tap(9);b.up(18);b.tap(8);b.tap(2);midi(b);b.dn(1);b.ms(60);b.up(1);b.ms(60);{const q=midi(b);ok(q.indexOf('90 28 3f')<0||q.slice(0,q.indexOf('90 28 3f')).filter(x=>x=='90 24 3f').length==8,'eerste step haalt alle 8 herhalingen '+q.filter(x=>x=='90 24 3f').length)}b.dn(1);b.ms(60);b.up(1);
finish(b);
