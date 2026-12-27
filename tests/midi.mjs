// Cutoff via MIDI: volgorde, waarden, omkeren, meerdere CC's, en niets sturen als het niet nodig is
import fs from 'fs'; import {boot,midi,BASE} from './bord.mjs';
let f=0,n=0; const ok=(c,m)=>{n++;console.log((c?'ok   ':'FOUT ')+m);if(!c)f++};
const img=fs.readFileSync('build/patched.bin'),o=JSON.parse(fs.readFileSync('build/patch.json')).cc,ee=fs.readFileSync(BASE+'/traces/boot_eeprom.bin');
const cfg=[40,74,235,40,102,255,255,255,255]; img.set(cfg,o);
const p=new Uint8Array(64); p.fill(0x18,1,17); p.set([24,28,31,33],1); p[0x32]=4;p[0x34]=15;p[0x36]=0xf0;p[0x37]=0xff; p[56]=0xd0;p[57]=0x0d; // steps 2 en 3 hoge C
ee.set(p,0); const q=p.slice(); q.fill(0,56); ee.set(q,64); // patroon 2 zonder cutoff
const b=await boot(img,{ee}); midi(b); b.usbAttach(); b.usbTx.length=0;
const play=ms=>{b.dn(1);b.ms(60);b.up(1);b.ms(ms);b.dn(1);b.ms(60);b.up(1);b.ms(60)};
play(1200); let m=midi(b); console.log(m.slice(0,16).join(' | ')); const u=[...b.usbTx];
const hi=['b0 4a 5e','b0 6b 21','b0 28 5e','b0 66 5e'],lo=['b0 4a 28','b0 6b 57','b0 28 28','b0 66 28'],i=m.indexOf('90 28 3f'),j=m.indexOf('90 2b 3f'),k=m.indexOf('90 2d 3f');
ok(''+m.slice(i-4,i)==''+hi,'vier CC\'s vlak voor de noot, MB33 II omgekeerd');
ok(m.filter(x=>x.startsWith('90')).every(x=>x.endsWith(' 3f')),'gewone noten op velocity 63');ok(j-i==2,'gelijke waarde wordt niet herhaald'); ok(''+m.slice(k-4,k)==''+lo,'step zonder cutoff gaat terug naar de basis');
ok(m.filter(x=>x.startsWith('b0')&&!x.startsWith('b0 7b')).length%4==0,'steeds complete groepen');
let s='';for(let a=0;a+3<u.length;a+=4)if(u[a]==0x0b)s+=u.slice(a+1,a+4).map(x=>x.toString(16)).join(' ')+',';ok(s.startsWith(hi.join()),'dezelfde CC\'s via USB');
b.tap(6); midi(b); play(700); m=midi(b); ok(m.some(x=>x.startsWith('90'))&&!m.some(x=>/^b0 (4a|6b|28|66)/.test(x)),'patroon zonder cutoff stuurt geen CC');
let low=0;for(let a=0x20001620;a<0x20001a20;a+=4)if(b.u32(a)){low=a;break} ok(low-0x20001620>200,'stackruimte over: '+(low-0x20001620)+' bytes');
console.log(n,'controles',f,'fouten'); process.exit(f?1:0);
