// Ringmodulatie: subdivisions vanaf G schakelen de gate op een heel veelvoud van de nootfrequentie
import fs from 'fs'; import {boot,midi,BASE} from './bord.mjs';
let f=0,n=0; const ok=(c,m)=>{n++;console.log((c?'ok   ':'FOUT ')+m);if(!c)f++};
const b=await boot('build/patched.bin',{ee:fs.readFileSync(BASE+'/traces/boot_eeprom.bin')});
const fine=t=>{for(let i=0;i<t*20;i++)if(!b.runCycles(8400))throw new Error(b.lastError)};
const T=()=>b.timers[0x40014400], gate=()=>(b.gpio[1].octl>>>5)&1, hz=()=>168e6/((T().psc+1)*(T().car+1))/2;
let edges=[],lg=gate();const gw=b.gpioChanged.bind(b);b.gpioChanged=i=>{gw(i);const g=gate();if(g!=lg){edges.push([b.insnTotal/168000,g]);lg=g}};
const play=()=>{b.dn(1);fine(60);b.setKey(1,0)}, stop=()=>{b.dn(1);fine(60);b.up(1);fine(80)};
const hang=m=>{let a={},bad=0;for(const x of m){const[s,k]=x.split(' ');if(s=='90'){if(a[k])bad++;a[k]=1}if(s=='80'){if(!a[k])bad++;a[k]=0}}return bad||Object.values(a).some(Boolean)};
const rate=(e)=>{const u=e.filter(x=>x[1]).map(x=>x[0]);return 1000*(u.length-1)/(u[u.length-1]-u[0])};
ok(T().ctl0==0,'timer staat uit na opstarten');
// 1: elke toets, op lage C (midi 36, 65,406 Hz)
b.tap(2); b.dn(4);
for(const[k,x]of[[11,2],[12,3],[13,4],[15,5],[16,8]]){b.dn(18);b.tap(k);edges=[];fine(150);const m=rate(edges);b.up(18);ok(T().ctl0&1&&Math.abs(hz()-65.406*x)<.05*x&&Math.abs(m-65.406*x)<65.4*x*.02,`${x}x de noot: timer ${hz().toFixed(2)} Hz, gate ${m.toFixed(1)} Hz`)}
b.dn(18);b.tap(10);b.up(18);ok(!(T().ctl0&1),'F# = 12 blijft op tempo, timer uit');
b.dn(18);b.tap(11);b.up(18);b.tap(17);ok(Math.abs(hz()-65.406)<.05,'octaaf lager: ring gaat mee '+hz().toFixed(2));b.tap(18);b.up(4);fine(150);edges=[]; /* de noot klinkt eerst zijn step uit */fine(60);ok(!(T().ctl0&1)&&!gate()&&!edges.length,'stil na loslaten');
// 2: patroon: C ring, rust, E ring 2 steps lang, G gewoon, G# ring + slide, B gewoon, rust, rust
b.tap(20);b.dn(8);b.dn(18);b.tap(12);b.up(18);b.tap(23);b.up(8);b.tap(11);b.dn(12);b.tap(21);b.dn(18);b.tap(13);b.up(18);b.up(12);b.tap(15);b.tap(20);b.tap(20);
const p=b.pat();ok(p[0x32]==9,'patroon van 9 steps '+p[0x32]);b.tap(2);midi(b);
const log=[];const T0=b.insnTotal;edges=[];b.setKey(1,1);let ls=-1;for(let i=0;i<2400;i++){fine(1);if(i==110)b.setKey(1,0);const s=b.u32(0x20000420);if(s!=ls&&b.u32(0x20000428)){log.push([b.insnTotal/168000,s]);ls=s}}
const m=midi(b);console.log(m.slice(0,16).join(' | '));
// begin van de tweede ronde; de teller staat tijdens een step al op de volgende
let i0=log.findIndex((x,i)=>i>2&&(x[1]%9)==1);const at=k=>log[i0+k]?.[0],seg=(k,a=0,z=1)=>{const s=at(k),l=at(k+1)-s;return edges.filter(e=>e[0]>=s+l*a&&e[0]<s+l*z)};
const lvl=t=>{let g=0;for(const e of edges){if(e[0]>t)break;g=e[1]}return g},mid=(k,a)=>lvl(at(k)+(at(k+1)-at(k))*a);
const near=(e,h)=>Math.abs(rate(e)-h)<h*.03;
ok(near(seg(0,.05,.85),65.406*2),'C klinkt met 2x: '+rate(seg(0,.05,.85)).toFixed(1));ok(!seg(0,.92).length&&!mid(0,.95),'dicht in het laatste achtste');
ok(!seg(1,.05,.98).length&&!mid(1,.5),'rust is stil');
{const e=edges.filter(x=>x[0]>at(2)+5&&x[0]<at(3)+(at(4)-at(3))*.85),g=e.slice(1).map((x,i)=>x[0]-e[i][0]);ok(near(e,82.407*3)&&Math.max(...g)<1000/82.407/6*1.2,'lange noot loopt zonder onderbreking door de step: '+rate(e).toFixed(1))}
ok(mid(4,.2)==1&&seg(4,.05,.45).length==0,'noot zonder ring is gewoon open');
ok(near(seg(5,.05,.98),103.826*4),'slide: ring loopt door tot het einde: '+rate(seg(5,.05,.98)).toFixed(1));
ok(mid(6,.2)==1&&seg(6,.05,.45).length==0,'noot na de slide blijft open');ok(!seg(7,.05).length&&!mid(7,.5),'rust daarna stil');
const c=k=>m.filter(x=>x.startsWith('90 '+k)).length;ok(Math.abs(c('24')-c('2b'))<=1&&c('24')>0,'MIDI: ring is een gewone lange noot '+[c('24'),c('2b')]);
stop();ok(!(T().ctl0&1)&&!gate(),'stop zet de timer en gate uit');edges=[];fine(100);ok(!edges.length,'stil na stop');ok(!hang([...m,...midi(b)]),'geen hangende noten');
// 3: stoppen midden in een ring
b.tap(2);b.dn(4);b.tap(23);b.tap(23);b.up(4);b.dn(18);b.tap(16);b.up(18);b.tap(2);midi(b);play();fine(120);ok(T().ctl0&1,'ring speelt');stop();edges=[];fine(100);ok(!(T().ctl0&1)&&!gate()&&!edges.length,'stop midden in een ring: stil');ok(!hang(midi(b)),'geen hangende noten na stop');
let low=0;for(let a=0x20001620;a<0x20001a20;a+=4)if(b.u32(a)){low=a;break} ok(low-0x20001620>200,'stackruimte over: '+(low-0x20001620));
console.log(n,'controles',f,'fouten');process.exit(f?1:0);
