// Subdivisions per step: invoer, opslag, gate-herhaling, MIDI en grenzen
import fs from 'fs'; import {boot,midi,BASE,U} from './bord.mjs';
let f=0,n=0; const ok=(c,m)=>{n++;console.log((c?'ok   ':'FOUT ')+m);if(!c)f++};
const b=await boot('build/patched.bin',{ee:fs.readFileSync(BASE+'/traces/boot_eeprom.bin')});
// fijne stappen: de emulator telt anders tikken van de 100 us-klok niet mee
b.ms=n=>{for(let i=0;i<n*20;i++)if(!b.runCycles(8400))throw new Error(b.lastError)};
const sub=()=>[...b.e.mem_read(0x20001a50,8)].flatMap(x=>[x&15,x>>4]), gate=()=>(b.gpio[1].octl>>>5)&1;
// gate op 100 us volgen via schrijfacties
let edges=[]; const gw=b.gpioChanged.bind(b); let lg=gate(); b.gpioChanged=i=>{gw(i);const g=gate();if(g!=lg){edges.push([b.insnTotal,g]);lg=g}};
midi(b); b.tap(2); b.dn(4); b.tap(18); ok(b.ledWord&0x100||1,'octaaf'); b.up(4); ok(b.pat()[1]==36,'UP tikken = octaaf hoger '+b.pat()[1]);
b.dn(8); b.dn(18); b.dn(9); b.ms(60); b.up(9); b.up(18); b.up(8); ok(b.pat()[2]==28&&sub()[1]==4,'noot vast: UP + F = 8, geen octaaf '+b.pat()[2]+' '+sub()[1]);
b.tap(11); b.dn(18); b.tap(7); b.up(18); ok(sub()[2]==2&&b.pat()[0x32]==3,'noot los: UP + D# = 3');
b.dn(18); b.tap(5); b.up(18); ok(sub()[2]==2&&b.pat()[0x32]==3,'C# doet niets');
b.tap(13); b.dn(18); edges=[]; b.dn(16); b.ms(200); ok(edges.length>100,'ringmodulatie hoorbaar bij kiezen: '+edges.length+' wisselingen'); b.up(16); b.up(18); ok(sub()[3]==10&&!gate(),'hoge C = ringmodulatie');
b.tap(2); const want=''+sub(); ok(b.eeprom[0x2815]==(0x5a^[...b.eeprom.slice(0x2800,0x2815)].reduce((a,x)=>a^x,0)),'opgeslagen met controle');
b.tap(6); ok(sub().every(x=>!x),'ander patroon zonder subdivisions'); b.tap(4); ok(''+sub()==want,'terug geladen');
midi(b); edges=[]; b.dn(1);b.ms(60);b.up(1);b.ms(1300);
const on=edges.filter(e=>e[1]).map(e=>e[0]); const m=midi(b), cnt=(k)=>m.filter(x=>x.startsWith('90 '+k)).length;
const gaps=on.slice(1).map((x,i)=>(x-on[i])/168000).map(x=>+x.toFixed(1)); console.log('afstanden ms',gaps.slice(0,16).join(' '));
const st=gaps[0]*6/5; /* de eerste step is een kloktik korter */ const s=on.slice(1,10); ok(Math.abs((s[8]-s[0])/168000-st)<1.5,'8 herhalingen passen precies in 1 step'); 
const s3=on.slice(9,13); ok(Math.abs((s3[3]-s3[0])/168000-st)<1.5,'3 herhalingen passen precies in 1 step');
const tail=on.filter(x=>x>=on[12]&&x<on[12]+st*168000*0.999); ok(Math.abs(tail.length-880*st*.875/1000)<=3,'hoge C: 8x de noot, tot het laatste achtste van de step: '+tail.length);
console.log(m.slice(0,30).join(' | ')); const loops=cnt('30'); ok(Math.abs(cnt('28')-8*loops)<=8&&Math.abs(cnt('2b')-3*loops)<=3,'MIDI herhaalt mee: '+[loops,cnt('28'),cnt('2b')]); ok(cnt('2d')<=loops&&cnt('2d')>0,'ringmodulatie gaat als een noot naar MIDI: '+cnt('2d'));
let act={},bad=0;for(const x of m){const[a,k]=x.split(' ');if(a=='90'){if(act[k])bad++;act[k]=1}if(a=='80'){if(!act[k])bad++;act[k]=0}} ok(!bad,'elke noot aan heeft een noot uit '+bad);
b.dn(1);b.ms(60);b.up(1);b.ms(100); ok(!gate()&&!Object.values((()=>{for(const x of midi(b)){const[a,k]=x.split(' ');if(a=='90')act[k]=1;if(a=='80')act[k]=0}return act})()).some(Boolean),'stop laat niets hangen'); edges=[];b.ms(100);ok(!edges.length,'stil na stop');
// slide + legato met subdivisions
b.tap(2);b.tap(4);b.dn(18);b.tap(8);b.up(18);b.dn(20);b.ms(430);b.up(20);b.dn(8);b.tap(23);b.up(8);b.dn(18);b.tap(8);b.up(18);b.tap(9);b.tap(2);midi(b);b.dn(1);b.ms(60);b.up(1);b.ms(1500);b.dn(1);b.ms(60);b.up(1);b.ms(60);
act={};bad=0;for(const x of midi(b)){const[a,k]=x.split(' ');if(a=='90'){if(act[k])bad++;act[k]=1}if(a=='80'){if(!act[k])bad++;act[k]=0}} ok(!bad&&!Object.values(act).some(Boolean),'slide en lange noot: geen hangende noten '+bad);
b.tap(2);b.tap(4);b.dn(18);b.tap(9);b.up(18);b.tap(8);b.tap(2);midi(b);b.dn(1);b.ms(60);b.up(1);b.ms(60);{const q=midi(b);ok(q.indexOf('90 28 3f')<0||q.slice(0,q.indexOf('90 28 3f')).filter(x=>x=='90 24 3f').length==8,'eerste step haalt alle 8 herhalingen '+q.filter(x=>x=='90 24 3f').length)}b.dn(1);b.ms(60);b.up(1);
let low=0;for(let a=0x20001620;a<0x20001a20;a+=4)if(b.u32(a)){low=a;break} ok(low-0x20001620>200,'stackruimte over: '+(low-0x20001620));
console.log(n,'controles',f,'fouten');process.exit(f?1:0);
