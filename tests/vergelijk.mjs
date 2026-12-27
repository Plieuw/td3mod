// node tests/vergelijk.mjs midi_notes usb_pattern ...  (zelfde invoer op origineel en aangepast)
import fs from 'fs'; import {TD3Board,MU,RE,BASE} from './bord.mjs';
const T=BASE+'/traces/',U=84000;
const snap=JSON.parse(fs.readFileSync(RE+'/emu/snapshot.json'));
const imgs=[RE+'/fw/td3_1.3.7_app.bin','build/patched.bin'].map(f=>fs.readFileSync(f));
async function run(img,sc){const b=new TD3Board(await MU());b.init(img);b.loadState(JSON.parse(JSON.stringify(snap)));b.e.mem_write(0x08002800,img);
 const L=fs.readFileSync(T+sc+'.script','utf8').split('\n').map(l=>l.replace(/#.*/,'').trim()).filter(Boolean).map(l=>l.split(/\s+/));const ev=[];let u=0,prev='',ml=0,ul=0;
 const go=n=>{for(let i=0;i<n;i++){if(!b.runCycles(U))throw new Error(b.lastError);const o=[b.timers[0x40000000].chcv[0],(b.gpio[1].octl>>>3)&5,(b.gpio[0].octl>>>3)&1,b.ledWord].join();if(o!=prev)ev.push('s '+o);prev=o;while(ml<b.midiTx.length)ev.push('m '+b.midiTx[ml++].toString(16));while(ul<b.usbTx.length)ev.push('u '+b.usbTx[ul++].toString(16));u++}};
 const h=a=>a.map(x=>parseInt(x,16)&255);const I=L.find(t=>t[0]=='init');const E=L.find(t=>t[0]=='eeprom');if(E)b.eeprom=new Uint8Array(fs.readFileSync(T+E[1]));
 b.adcChannels=I?[+I[1],parseInt(I[2],16),parseInt(I[3],16)]:[1527,0x400,0x200];for(let i=0;i<150;i++)b.runCycles(U);b.midiTx.length=b.usbTx.length=0;
 for(const t of L)switch(t[0]){case'key':b.setKey(+t[1],1);go(+t[2]);b.setKey(+t[1],0);go(+t[3]);break;case'down':b.setKey(+t[1],1);break;case'up':b.setKey(+t[1],0);break;case'wait':go(+t[1]);break;case'adc':b.adcChannels[+t[1]]=parseInt(t[2],16);go(+t[3]);break;case'rx':b.midiRx(h(t.slice(1)));break;case'urx':b.usbMidiRx(h(t.slice(1)));break;case'usbcfg':b.usbAttach();break;case'usbenum':b.usbEnumerate();break;case'uep':b.usbHostOut(h(t.slice(1)));break;case'uctrl':b.usbControl(h(t.slice(1)));break;case'trig':b.trigInput(+t[1]);break;case'trigclk':b.trigClockEdge()}
 return{ev,ee:b.eeprom,u}}
for(const sc of process.argv.slice(2)){try{const[a,c]=[await run(imgs[0],sc),await run(imgs[1],sc)];
 const nm=e=>e.filter(x=>x[0]!='s').map(x=>x.replace(/ 7d$/,' 70').replace(/ 3f$/,' 50')).join(' '),ns=e=>e.filter(x=>x[0]=='s').map(x=>x.split(',').slice(0,3).join()).filter((x,i,q)=>x!=q[i-1]).join(' ');
 const sa=ns(a.ev).split(' '),sb=ns(c.ev).split(' ');let md=0;for(let i=0;i<sa.length;i++){const d=Math.abs(parseInt(sa[i])-parseInt(sb[i]));if(d>md)md=d}if(md)console.log('  max cv verschil',md,'van 255 per halve toon');const ed=[];for(let i=0;i<65536;i++)if(a.ee[i]!=c.ee[i])ed.push(i);const bad=ed.filter(i=>!(i<4096&&(i&63)>=56));
 console.log(sc,a.u,'midi/usb',nm(a.ev)==nm(c.ev)?'same':'DIFF','cv/gate',ns(a.ev)==ns(c.ev)?'same':'DIFF '+ns(a.ev).split(' ').length+'/'+ns(c.ev).split(' ').length,'eeprom outside cutoff bytes',bad.length)}catch(e){console.log(sc,'ERR',e.message)}}
