// node tests/zelfde.mjs opnemen firmware.bin zaad opname.json   (een paar minuten; verschillende zaden tegelijk)
// node tests/zelfde.mjs vergelijk oud.json nieuw.json
// Geeft twee versies dezelfde willekeurige bediening en vergelijkt wat eruit komt: gate, filter,
// toonhoogte, ringmodulatie, MIDI, lampjes, patroon en EEPROM. Voor het herschrijven zonder ander gedrag.
import fs from 'fs'; import {boot,midi,BASE,U} from './bord.mjs';
const [,,wat,p1,p2,p3]=process.argv,zaad=+p2;
async function run(img){
 const b=await boot(img,{ee:fs.readFileSync(BASE+'/traces/boot_eeprom.bin')}),blocks=[];
 let x=zaad*2654435761>>>0||1;const R=n=>{x^=x<<13;x^=x>>>17;x^=x<<5;x>>>=0;return x%n};
 let cur=null;midi(b);
 const ms=n=>{for(let i=0;i<n*4;i++){if(!b.runCycles(U/2))throw new Error(b.lastError);
  const T0=b.timers[0x40012c00],T1=b.timers[0x40000000],RT=b.timers[0x40014400],ring=RT&&RT.ctl0&1;
  cur.s.push([ring?2:b.gpio[1].octl>>5&1,T0.chcv[0]/(T0.car+1),T1.chcv[0]/(T1.car+1),T0.car,T1.car,ring?RT.car:0,b.gpio[1].octl>>3&1,b.gpio[0].octl>>3&1])}};
 const dn=k=>{b.setKey(k,1);ms(30)},up=k=>{b.setKey(k,0);ms(30)},tap=k=>{dn(k);up(k)},nk=()=>4+R(13);
 const act=(name,f)=>{cur={name,s:[]};f();ms(20);cur.m=midi(b);cur.led=b.u32(0x20000398);cur.pat=b.pat().join();cur.st=[b.r8(0x20000364),b.u32(0x20000428),b.u32(0x20000420)].join();blocks.push(cur)};
 const FN=3,DN=17,UP=18,AC=19,TM=20,SL=21,BK=22,NX=23;
 const withKey=(m,k)=>[`${m}+${k}`,()=>{dn(m);tap(k);up(m)}];
 const edit=()=>{const k=nk();return[withKey(FN,k),withKey(UP,k),withKey(DN,k),withKey(AC,k),withKey(SL,k),withKey(FN,AC),withKey(FN,TM),withKey(FN,SL),withKey(FN,UP),withKey(FN,DN),
  ['vibrato',()=>{dn(DN);dn(UP);up(UP);up(DN)}],['UP',()=>tap(UP)],['DOWN',()=>tap(DN)],['ACC',()=>tap(AC)],['SLIDE',()=>tap(SL)],['TIME',()=>tap(TM)],['NEXT',()=>tap(NX)]][R(17)]};
 const N=6,F=[1,3,5,6,8,10,0,2,4,7,9,11,12]; // elk zaad: een ander deel van alle toetsen, en willekeurige handelingen
 act('PITCH',()=>tap(2));
 for(let i=0;i<5;i++){const q=4+F[(zaad*5+i)%13],w=[()=>withKey(DN,q),()=>withKey(FN,SL),()=>withKey(FN,AC),()=>withKey([AC,SL][i&1],4+R(8)),()=>withKey(FN,q)];
  act('noot met alles '+i,()=>{const h=4+R(13);dn(h);for(const e of [withKey(UP,4+F[(zaad*5+i+6)%13]),w[(i+zaad)%5]()]){cur.name+=' '+e[0];e[1]()}if(R(3)==0)tap([TM,NX][R(2)]);up(h)})}
 for(let i=0;i<N;i++){const c=R(14),k=nk();
  if(c<8)act('noot '+k,()=>{dn(k);for(let j=R(4);j--;){const e=edit();cur.name+=' '+e[0];e[1]()}up(k);if(R(3)==0)ms(R(150))});
  else if(c<11){const e=edit();act(e[0],e[1])}
  else if(c==11)act('BACK',()=>tap(BK));
  else if(c==12)act('TIME lang',()=>{dn(TM);ms(430);up(TM)});
  else if(R(4)==0)act('uit/in',()=>{tap(2);ms(40);tap(2)})}
 act('START',()=>{dn(1);ms(100);up(1)});
 for(let i=0;i<4;i++){const q=4+F[(zaad*4+i)%13],m=[UP,DN][(i+zaad)&1];act(`live ${m}+${q}`,()=>{dn(m);dn(q);ms(150+R(100));up(q);up(m)})}
 for(let i=0;i<N;i++){const c=R(12),k=nk(),k2=nk(),m=[DN,UP,AC,SL][R(4)];
  if(c<6)act(`live ${m}+${k}`,()=>{dn(m);b.setKey(k,1);ms(20+R(200));if(R(2))up(m);b.setKey(k,0);ms(30);b.setKey(m,0);ms(30)});
  else if(c==6)act(`live DN+${k} UP+${k2}`,()=>{dn(DN);dn(k);up(DN);dn(UP);if(k2!=k){dn(k2);ms(R(300));up(k2)}up(UP);up(k)});
  else if(c==7)act('live LFO',()=>{dn(DN);dn(UP);dn(5);ms(R(250));up(5);up(UP);up(DN)});
  else if(c==8)act('live ACC+SLIDE',()=>{dn(AC);dn(SL);ms(R(300));tap(k);up(SL);ms(R(100));up(AC)});
  else if(c==9)act('tik '+m,()=>tap(m));
  else if(c==10)act('STOP/START',()=>{dn(1);ms(100);up(1);ms(R(200));dn(1);ms(100);up(1)});
  else act('spelen',()=>ms(R(300)))}
 act('STOP',()=>{dn(1);ms(100);up(1);ms(100)});// kopieren naar een ander patroon en dat spelen
 act('kopie',()=>{dn(FN);tap(12);up(FN);tap(4+R(8));dn(FN);tap(14);up(FN);ms(60)});
 act('kopie spelen',()=>{dn(1);ms(100);up(1);ms(900);dn(1);ms(100);up(1);ms(100)});act('PITCH',()=>{tap(2);ms(50)});
 return{zaad,blocks,ee:[...b.eeprom]}}
if(wat=='opnemen'){fs.writeFileSync(p3,JSON.stringify(await run(p1)));process.exit(0)}
const [a,c]=[p1,p2].map(f=>JSON.parse(fs.readFileSync(f)));
let bad=0;const say=(i,w)=>{if(bad++<12)console.log(`VERSCHIL ${i} ${a.blocks[i]?.name}: ${w}`)};
// het tijdstip mag een paar kwart ms schelen: elke meting moet binnen het venster ook in de ander voorkomen
const W=12,near=(p,q,i,ch,tol)=>{for(let d=0;d<=W;d++)for(const j of[i-d,i+d])if(q[j]&&Math.abs(q[j][ch]-p[i][ch])<=tol)return true;return i>=p.length-W||i<W};
const names=['gate','filter','toonhoogte','filterdraaggolf','toondraaggolf','ringperiode','accent','slide'],tol=[0,.012,.0025,0,0,0,0,0];
a.blocks.forEach((x,i)=>{const y=c.blocks[i];
 if(x.name!=y.name||x.s.length!=y.s.length)return say(i,'andere loop');
 for(let ch=0;ch<8;ch++){let n=0,first;for(const[p,q]of[[x.s,y.s],[y.s,x.s]])for(let j=0;j<p.length;j++)if(!near(p,q,j,ch,tol[ch])){n++;first??=`${j/4} ms: ${x.s[j][ch]} / ${y.s[j][ch]}`}if(n)say(i,`${names[ch]} ${n}x, ${first}`);
  if(ch==0){const hi=z=>z.s.filter(v=>v[0]==1).length;if(Math.abs(hi(x)-hi(y))>8+x.s.length*.004)say(i,`gate open ${hi(x)/4} / ${hi(y)/4} ms`)}}
 const notes=z=>z.m.filter(v=>v[0]!='b').join(' '),cc=z=>z.m.filter(v=>v[0]=='b').length;
 if(notes(x)!=notes(y)){const nx=notes(x),ny=notes(y);if(!(nx.startsWith(ny.slice(0,-9))||ny.startsWith(nx.slice(0,-9))))say(i,`MIDI ${nx} / ${ny}`)}
 if(Math.abs(cc(x)-cc(y))>12)say(i,`CC ${cc(x)} / ${cc(y)}`);
 if(x.pat!=y.pat)say(i,'patroon '+x.pat+' / '+y.pat); if(x.st!=y.st)say(i,'stand '+x.st+' / '+y.st);
 if(x.led!=y.led)say(i,`lampjes ${x.led.toString(16)} / ${y.led.toString(16)}`)});
{let n=0,f;for(let i=0;i<65536;i++)if(a.ee[i]!=c.ee[i]){n++;f??=i}if(n)say(0,`EEPROM ${n} bytes, vanaf ${f.toString(16)}`)}
const alles=a.blocks.flatMap(x=>x.s),soorten=ch=>new Set(alles.map(v=>v[ch].toFixed(3))).size;
// zonder geluid zegt 'geen verschillen' niets
if(alles.filter(v=>v[0]).length<alles.length/10||soorten(1)<20||soorten(2)<5||a.blocks.filter(x=>x.st.split(',')[1]=='1').length<5)say(0,'te weinig gebeurd om iets te vergelijken');
console.log(`gate ${alles.filter(v=>v[0]).length/40|0}/${alles.length/40|0} x 10 ms open, ${soorten(1)} filterstanden, ${soorten(2)} toonhoogten, ${a.blocks.reduce((n,x)=>n+x.m.length,0)} MIDI`);
console.log(`zaad ${a.zaad}: ${a.blocks.length} handelingen, ${a.blocks.reduce((n,x)=>n+x.s.length,0)/4000|0} s, ${bad} verschillen`);process.exitCode=bad?1:0;
