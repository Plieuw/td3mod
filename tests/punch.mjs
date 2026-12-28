// Punch: ACCENT / SLIDE inhouden. Verloop van filter, pitch, gate en accent; opslag; punch-in tijdens play
import fs from 'fs'; import {boot,midi,BASE} from './bord.mjs';
let f=0,n=0; const ok=(c,m)=>{n++;console.log((c?'ok   ':'FOUT ')+m);if(!c)f++};
const b=await boot('build/patched.bin',{ee:fs.readFileSync(BASE+'/traces/boot_eeprom.bin')});
const fine=t=>{for(let i=0;i<t*20;i++)if(!b.runCycles(8400))throw new Error(b.lastError)};
const di=b.deliverException.bind(b);b.deliverException=k=>{try{di(k)}catch(e){console.log('FOUT interrupt',k,String(e));f++;throw e}};
const T0=()=>b.timers[0x40012c00],T1=()=>b.timers[0x40000000],pin=(p,k)=>b.gpio[p].octl>>>k&1;
const st=()=>({pwm:T0().chcv[0],cv:T1().chcv[0],gate:pin(1,5),acc:1-pin(1,3),sl:pin(0,3)});
const lo=st().pwm, play=()=>{b.dn(1);fine(60);b.setKey(1,0)}, stop=()=>{b.dn(1);b.ms(60);b.up(1);b.ms(80)};
const combo=(m,k)=>{b.dn(m);b.tap(k);b.up(m)};
// alle noten in de volgende ms opnemen, in blokjes van 0,1 ms; een noot begint als de gate opkomt na 20 ms stilte of als de CV springt
const rec=ms=>{const r=[];for(let i=0;i<ms*10;i++){if(!b.runCycles(8400)||!b.runCycles(8400))throw new Error(b.lastError);r.push(st())}return r};
const notes=r=>{const o=[];let off=0;r.forEach((x,i)=>{if(x.gate&&off>150&&i)o.push(i);off=x.gate?0:off+1});return o.map(i=>r.slice(Math.max(0,i-3),i+260))};
const cvn=x=>Math.round((x-6120)/255)+24;
const sum=a=>({open:a.filter(x=>x.pwm==0x1a3f).length/10,cv:[...new Set(a.map(x=>cvn(x.cv)))].slice(-3),gates:a.filter((x,i)=>i&&x.gate&&!a[i-1].gate).length,acc:a.filter(x=>x.acc).length/10,sl:a.filter(x=>x.sl).length/10,end:a.at(-1)});
b.tap(2);
b.dn(4);combo(19,6);b.up(4);          // C: ACCENT + D = klik
b.dn(6);combo(19,8);b.up(6);          // D: ACCENT + E = pomp
b.dn(8);combo(21,6);b.up(8);          // E: SLIDE + D = octaaf val
b.tap(9);combo(21,9);combo(19,9);     // F: na loslaten SLIDE + F, ACCENT + F = octaaf omhoog + beide
b.dn(11);b.tap(19);b.tap(21);b.up(11);// G: gewoon accent en slide
b.tap(13);                            // A: niets
ok(b.pat()[0x15]==1&&b.pat()[0x25]==1&&[1,2,3,4,6].every(i=>!b.pat()[0x10+i]&&!b.pat()[0x20+i]),'tikken = accent / slide, inhouden + toets = punch');
b.tap(2);ok([...b.eeprom.slice(0x2818,0x2820)].join()==[0x21,0xf4,0,0,0,0,0,0].join(),'opgeslagen '+[...b.eeprom.slice(0x2818,0x2820)].map(x=>x.toString(16)));
midi(b);play();let r=notes(rec(1900));while(cvn(r[0].at(-1).cv)!=24)r=r.slice(1);const s=r.map(sum);s.forEach((x,i)=>console.log(i,JSON.stringify(x)));
ok(s[0].open>3.5&&s[0].open<4.5&&!s[0].acc&&s[0].gates==1&&Math.abs(s[0].end.pwm-lo)<2,'klik: filter 4 ms open, dan terug');
ok(!s[1].open&&s[1].gates>=6&&s[1].acc>11&&s[1].acc<13&&s[1].end.gate&&!s[1].end.acc,'pomp: '+s[1].gates+' gates, accent '+s[1].acc+' ms');
ok(s[2].cv.includes(40)&&s[2].cv.at(-1)==28&&cvn(s[2].end.cv)==28&&s[2].end.sl&&s[2].gates==1,'val: start een octaaf hoger, dan slide-cap aan');
ok(s[3].cv.includes(17)&&cvn(s[3].end.cv)==29&&s[3].open>3.5&&s[3].gates>=6,'octaaf lager omhoog, met klik en pomp');
ok(s[4].acc>20&&!s[4].open&&s[4].gates==1&&cvn(s[4].end.cv)==31,'gewoon accent blijft gelijk');
stop();let m=midi(b);const hang=m=>{let a={},x=0;for(const l of m){const[q,k]=l.split(' ');if(q=='90'){if(a[k])x++;a[k]=1}if(q=='80'){if(!a[k])x++;a[k]=0}}return x||Object.values(a).some(Boolean)};
ok(!hang(m),'MIDI: punch stuurt geen extra noten, niets hangt');ok(!pin(1,5)&&Math.abs(T0().chcv[0]-lo)<2,'stil en filter normaal na stop');
// punch-in: ander patroon zonder punch
b.tap(2);for(const k of [4,4,4,4])b.tap(k);b.tap(2);const sec=()=>b.r8(0x20000365),s0=sec();play();fine(100);
r=notes(rec(300)).map(sum);ok(r.length&&r.every(x=>!x.open&&x.gates==1),'zonder knop geen punch');
b.setKey(19,1);fine(130);r=notes(rec(350)).map(sum);ok(r.length>1&&r.slice(0,-1).every(x=>x.open>3&&x.gates>=6),'ACCENT inhouden = klik + pomp op elke noot');
b.dn(6);b.up(6);fine(100);r=notes(rec(300)).map(sum);ok(r.slice(0,-1).every(x=>x.open>3&&x.gates==1),'+ D = alleen klik');b.setKey(19,0);b.ms(130);
r=notes(rec(300)).map(sum);ok(r.every(x=>!x.open),'loslaten = weg');ok(sec()==s0,'inhouden wisselt geen sectie');
b.setKey(21,1);fine(130);b.dn(8);b.up(8);fine(100);r=notes(rec(300)).map(sum);ok(r.slice(0,-1).every(x=>x.cv.includes(48)),'SLIDE + E = twee octaven');b.setKey(21,0);b.ms(130);ok(sec()==s0,'SLIDE inhouden wisselt geen sectie');
b.dn(21);b.up(21);b.ms(900);ok(sec()!=s0,'kort tikken op SLIDE = sectie B');b.dn(19);b.up(19);b.ms(900);ok(sec()==s0,'kort tikken op ACCENT = sectie A');
stop();ok(!hang(midi(b).filter((x,i,a)=>i>=a.findIndex(y=>y.startsWith('90'))))&&!pin(1,5),'niets hangt na punch-in');
// samen met de klokeffecten: timers en CV kloppen na afloop
for(const k of [8,7]){b.tap(2);b.dn(4);combo(17,k);combo(19,6);combo(21,6);b.ms(40);const v=T1(),w=T0();ok(cvn(v.chcv[0]*16800/(v.car+1))==24&&Math.abs(w.chcv[0]/(w.car+1)-lo/6720)<.004,'terug na punch met klokeffect '+(k==8?'filter':'oscillator'));b.up(4);b.tap(2)}
// oude opslag (zonder punch) blijft geldig
{const ee=Buffer.from(b.eeprom);ee.fill(0xff,0x2816,0x2820);ee[0x2800]=3;ee[0x2814]&=15;let x=0x5a;for(let i=0;i<21;i++)x^=ee[0x2800+i];ee[0x2815]=x;const c=await boot('build/patched.bin',{ee});ok(c.r8(0x20001a50)==3&&[0,1,2,3,4,5,6,7].every(i=>!c.r8(0x20001a68+i)),'subdivisions van de vorige versie blijven, punch leeg')}
// vibratoversie: eigen controle op byte 24, nog geen punch
{const ee=Buffer.from(b.eeprom);ee.fill(0xff,0x2816,0x2820);ee[0x2814]&=15;let x=0x5a;for(let i=0;i<21;i++)x^=ee[0x2800+i];ee[0x2815]=x;ee[0x2816]=5;ee[0x2817]=0x80;ee[0x2818]=0x5a^5^0x80;const c=await boot('build/patched.bin',{ee});ok(c.r8(0x20001a66)==5&&c.r8(0x20001a67)==0x80&&[0,1,2,3,4,5,6,7].every(i=>!c.r8(0x20001a68+i)),'vibrato van de vorige versie blijft, punch leeg')}
// vibrato en punch op dezelfde noot, opslaan, opnieuw starten, afspelen
b.tap(2);b.dn(4);b.dn(17);b.dn(18);b.up(18);b.up(17);combo(21,6);combo(19,6);b.up(4);b.tap(13);b.tap(2);b.ms(60);
{const c=await boot('build/patched.bin',{ee:Buffer.from(b.eeprom)});ok(c.r8(0x20001a66)==1&&c.r8(0x20001a68)==5,'vibrato + punch samen bewaard: '+c.r8(0x20001a66)+' '+c.r8(0x20001a68))}
play();{const q=rec(700),a=q.filter(x=>x.cv<7000).map(x=>x.cv-6120);ok(q.some(x=>cvn(x.cv)==36)&&Math.max(...a)<=132&&Math.min(...a)>=-132&&Math.max(...a)>100&&Math.min(...a)<-100,'vibrato blijft rond de noot na de octaafval: '+Math.min(...a)+'..'+Math.max(...a))}
stop();
let low=0;for(let a=0x20001620;a<0x20001a20;a+=4)if(b.u32(a)){low=a;break} ok(low-0x20001620>200,'stackruimte over: '+(low-0x20001620));
console.log(n,'controles',f,'fouten');process.exit(f?1:0);
