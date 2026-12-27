import {boot} from './bord.mjs'; import fs from 'fs';
const ee=fs.readFileSync('build/ee1.bin');ee.set([0xd0,0x30,0x05,0,0,0,0,0],56); let f=0,n=0; const ok=(c,m)=>{n++;if(!c){f++;console.log('FAIL',m)}};
const b=await boot('build/patched.bin',{ee}); ok(b.cut().some(x=>x>0&&x<14),'loads cutoffs at boot '+b.cut());
const want=''+b.cut(), pat=''+b.pat();
b.dn(3);b.tap(12);b.up(3); b.tap(9); b.dn(3);b.tap(14);b.up(3);b.ms(60); ok(''+b.cut()==want&&''+b.pat()==pat,'copy paste'); 
b.tap(4);b.tap(9);ok(''+b.cut()==want,'paste persisted');
b.dn(0);b.dn(1);b.ms(150);b.up(0);b.up(1);b.ms(200);ok(''+b.pat()!=pat&&b.cut().every(x=>!x),'random clears cutoffs '+b.cut()); if(b.r8(0x20000428))b.tap(1);
b.dn(9);b.dn(0);b.ms(120);b.up(0);b.up(9);b.ms(60);ok((b.pat()[0x36]&255)==255&&b.cut().every(x=>!x),'clear pattern');
// mode knob turned while holding a note
b.tap(4);b.tap(2);b.dn(8);b.adcChannels[2]=0x600;b.ms(300);ok(b.r8(0x20000364)==0&&!((b.gpio[1].octl>>5)&1),'mode change ends note');b.up(8);b.adcChannels[2]=0x200;b.ms(300);
// fuzz
let x=99991;for(let i=0;i<260;i++){x^=x<<13;x^=x>>>17;x^=x<<5;x>>>=0;b.setKey(x%24,(x>>>8)&1);b.ms(8+((x>>>12)%40));const l=b.pat()[0x32],sp=b.lastError;if(sp||l<1||l>16){ok(0,'fuzz '+i+' '+sp+' '+l);break}} ok(1);
for(let k=0;k<24;k++)b.setKey(k,0);b.ms(400);const pc=b.pc();b.ms(20);
let paint=0;for(let a=0x20001b00;a<0x20002000;a+=4)if(b.u32(a))paint++;console.log('ram past add-on touched',paint);
// update request over USB: must reset into the loader
let rst=0;const w=b.onWritePpb.bind(b);b.onWritePpb=(a,s,v)=>{if((a>>>0)==0xe000ed0c)rst=v>>>0;return w(a,s,v)};
if(b.r8(0x20000428)){b.dn(1);b.ms(100);b.up(1)} b.usbAttach();const m=[0xf0,0,0x20,0x32,0,1,0x0a,3,0x30,0xf7],p=[];for(let i=0;i<m.length;i+=3){const c=m.slice(i,i+3);p.push(m.length-i>3?4:4+c.length,...c,...Array(3-c.length).fill(0))}
b.usbMidiRx(p);try{b.ms(400)}catch(e){console.log('after update request:',e.message)} console.log('reset request',rst.toString(16));ok((rst&4)&&(rst>>>16)==0x5fa,'enters update mode');
console.log(n,'checks',f,'failed');
process.exit(f?1:0);
