// Cutoffbeweging, LFO en klokeffecten: invoer, opslag, verloop, timerfrequentie, MIDI en herstel na stop
import fs from 'fs'; import {boot,midi,BASE} from './bord.mjs';
let f=0,n=0; const ok=(c,m)=>{n++;console.log((c?'ok   ':'FOUT ')+m);if(!c)f++};
const b=await boot('build/patched.bin',{ee:fs.readFileSync(BASE+'/traces/boot_eeprom.bin')});
const fine=t=>{for(let i=0;i<t*20;i++)if(!b.runCycles(8400))throw new Error(b.lastError)};
const di=b.deliverException.bind(b);let isr='';b.deliverException=k=>{try{di(k)}catch(e){isr+=k+' '+e;throw e}};
const T0=()=>b.timers[0x40012c00],T1=()=>b.timers[0x40000000],hz=t=>168e6/((t.psc+1)*(t.car+1)),duty=t=>t.chcv[0]/(t.car+1);
const FN=(k)=>{b.dn(3);b.tap(k);b.up(3)}, play=()=>{b.dn(1);fine(60);b.setKey(1,0)}, stop=()=>{b.dn(1);b.ms(60);b.up(1);b.ms(80)};
const hang=m=>{let a={},bad=0;for(const x of m){const[s,k]=x.split(' ');if(s=='90'){if(a[k])bad++;a[k]=1}if(s=='80'){if(!a[k])bad++;a[k]=0}}return bad||Object.values(a).some(Boolean)};
const track=ms=>{const r=[];for(let i=0;i<ms;i++){fine(1);r.push(+(duty(T0())*6720).toFixed(0))}return r};
const lo=T0().chcv[0], top=lo+Math.floor((0x1a3f-lo)*80/127);
// 1: slide van C=dicht (waarde 1) naar open, 4 steps lang
b.tap(2); b.tap(4);b.dn(3);b.tap(4);b.tap(21);b.up(3); b.tap(23);b.tap(23);b.tap(23);
b.tap(8);FN(16); b.tap(2); midi(b); play(); let r=track(480); const m1=midi(b);
let mono=r.slice(20,440).every((x,i,a)=>!i||x>=a[i-1]-1),jump=Math.max(...r.slice(20,440).map((x,i,a)=>i?x-a[i-1]:0)); ok(mono&&jump<40&&r[20]<lo+200&&Math.max(...r)>=top-30,`slide loopt vloeiend van ${r[20]} naar ${Math.max(...r)}, grootste sprong ${jump}`);
const c74=m1.filter(x=>x.startsWith('b0 4a')).map(x=>parseInt(x.split(' ')[2],16)); ok(c74.length>8&&c74.slice(0,9).every((x,i,a)=>!i||x>=a[i-1]),'CC 74 glijdt mee: '+c74.slice(0,16)); stop();
ok(Math.abs(T0().chcv[0]-lo)<2,'filter terug naar de knop na stop');
// 2: openen per herhaling
b.tap(2); b.tap(4);b.dn(3);b.tap(4);b.tap(21);b.tap(21);b.up(3);b.dn(18);b.tap(9);b.up(18);b.tap(20);b.tap(20);b.tap(20);b.tap(2);midi(b);play();fine(700);
let m=midi(b);const i0=m.indexOf('90 24 3f',1),st=[];let cur=null;for(const x of m){if(x.startsWith('b0 4a'))cur=parseInt(x.split(' ')[2],16);if(x=='90 24 3f')st.push(cur)}
console.log('CC per herhaling',st.join(' '));ok(new Set(st.slice(0,8)).size==8&&st.slice(1,8).every((x,i)=>x>st[i])&&st[8]==st[0],'8 herhalingen gaan elk verder open, daarna opnieuw'); stop();ok(!hang([...m,...midi(b)]),'geen hangende noten');
// 3: LFO
b.tap(2);b.tap(4);b.tap(4);b.tap(4);b.tap(4);FN(19);b.tap(2);ok(b.eeprom[0x2814]==1,'LFO 1 maat opgeslagen');play();r=track(2100);const mx=r.indexOf(Math.max(...r.slice(0,1990)));const mn=1200+r.slice(1200,2100).indexOf(Math.min(...r.slice(1200,2100)));console.log('LFO top op',mx,'dal op',mn,'waarden',Math.max(...r),Math.min(...r));ok(Math.abs(mn-2*mx)<120&&Math.abs(Math.max(...r)-lo-(0x1a3f-lo)*40/127)<40,'LFO is een driehoek over 1 maat');stop();
ok(Math.abs(T0().chcv[0]-lo)<2,'filter terug na LFO');
// 4: effecten
b.tap(2);b.dn(4);b.dn(17);b.tap(8);const f1=hz(T0()),d1=duty(T0());ok(Math.abs(f1-65.406)<.1&&Math.abs(d1-lo/6720)<.003,`filter op de noot: ${f1.toFixed(2)} Hz, zelfde gemiddelde`);
b.up(17);b.up(4);ok(T0().car==6719&&T0().psc==0&&Math.abs(T0().chcv[0]-lo)<2,'timer normaal na loslaten');ok(b.pat()[1]==24,'DOWN + toets is geen octaaf');
b.dn(6);const cv=T1().chcv[0]/16800;b.dn(17);b.tap(7);const f2=hz(T1());ok(Math.abs(f2-73.416)<.1&&Math.abs(duty(T1())-cv)<.0002,`oscillator op de noot: ${f2.toFixed(2)} Hz, CV gelijk`);b.up(17);b.up(6);ok(T1().car==16799&&Math.abs(T1().chcv[0]/16800-cv)<.0002,'pitch-CV terug');
b.tap(8);b.dn(17);b.dn(16);ok(Math.abs(hz(T0())-82.407*8)<1,'laatste noot, hoge C = 8x '+hz(T0()).toFixed(1));b.up(16);b.up(17);b.tap(9);b.dn(5);b.tap(17);b.up(5);ok(b.pat()[5]==13,'DOWN tikken = octaaf lager '+b.pat()[5]);
b.tap(2);b.tap(6);b.tap(4);play();const seen=new Set();for(let i=0;i<1000;i++){fine(1);seen.add(Math.round(hz(T0()))+'/'+Math.round(hz(T1())))}console.log([...seen].join(' '));ok(['65/10000','25000/73','659/10000','25000/10000'].every(x=>seen.has(x))&&seen.size==4,'per step het juiste effect na herladen');stop();ok(T0().car==6719&&T1().car==16799&&Math.abs(T0().chcv[0]-lo)<2,'alles normaal na stop');ok(!hang(midi(b)),'geen hangende noten met effecten');
b.dn(2);b.up(2);b.tap(4);b.tap(2);ok(b.eeprom.slice(0x2800,0x2815).every(x=>!x),'nieuw patroon begint zonder effecten');
// 5: losse instelling tijdens afspelen, wissel op de tel
b.tap(6);b.tap(2);for(const k of [4,6,8,9,11,13,15,16])b.tap(k);b.tap(2);const p8=''+b.pat();
const sq=()=>b.u32(0x20000420),fq=()=>Math.round(hz(T0()))+'/'+Math.round(hz(T1()));midi(b);play();fine(150);
const sw=(ks,want)=>{for(const k of ks)b.setKey(k,1);let last=fq(),at=[],t=0;for(let i=0;i<1100;i++){fine(1);if(i==70)for(const k of ks)b.setKey(k,0);const x=fq(),on=x!='25000/10000';if(on!=(last!='25000/10000')){at.push(sq());last=x}}return at};
let a1=sw([17,8]);console.log('aan op step',a1,fq());ok(a1.length==1&&(a1[0]-1)%4==0 /* de teller staat dan al een step verder */,'DOWN + E tijdens play gaat aan op een tel');ok(''+b.pat()==p8,'patroon verandert niet');
fine(1000);ok(T0().car!=6719,'blijft aan na loslaten');stop();ok(T0().car==6719,'timer normaal na stop');play();fine(150);ok(T0().car!=6719,'nog aan na opnieuw START');
a1=sw([2,17,7]);ok(T1().car!=16799||T1().psc>0,'met PITCH ingehouden werkt het ook '+fq());stop();midi(b);play();fine(300);{const q=midi(b).filter(x=>x.startsWith('90'));ok(q[0]=='90 24 3f','geen transpose: '+q[0])}
a1=sw([17,4]);ok(a1.length==1&&(a1[0]-1)%4==0 /* de teller staat dan al een step verder */,'lage C zet het uit op een tel '+a1);stop();ok(!hang(midi(b)),'geen hangende noten bij wisselen');
b.tap(2);b.dn(17);b.dn(8);ok(''+b.pat()==p8&&T0().car!=6719&&((b.gpio[1].octl>>>5)&1),'in PITCH MODE direct hoorbaar op een bestaand patroon');b.up(8);b.up(17);b.dn(17);b.tap(4);b.up(17);b.tap(2);
let low=0;for(let a=0x20001620;a<0x20001a20;a+=4)if(b.u32(a)){low=a;break} ok(low-0x20001620>200,'stackruimte over: '+(low-0x20001620));
ok(!isr,'geen vastlopende interrupts '+isr);console.log(n,'controles',f,'fouten');process.exit(f?1:0);
