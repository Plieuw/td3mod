// LFO per noot: de golf loopt gelijkmatig door onder ties, rusten, slides en noten zonder LFO
import {boot,midi,hang,ok,finish} from './bord.mjs';
const b=await boot(),{fine}=b;
const T0=b.timers[0x40012c00],pwm=()=>T0.chcv[0],lo=pwm(),amp=(0x1a3f-lo)*80/127,step=()=>b.u32(0x20000420);
const lfo=(acc,k)=>{b.dn(3);b.dn(acc);b.tap(k);b.up(acc);b.up(3)},fx=()=>{lfo(19,14);lfo(20,16)}; // 32 steps, vol
b.tap(2);
b.dn(4);b.tap(23);b.tap(23);fx();b.up(4);   // 1-3: noot met twee ties
b.tap(20);b.tap(20);                        // 4-5: rusten
b.dn(6);b.tap(21);fx();b.up(6);             // 6: slide naar 7
b.dn(8);fx();b.up(8);b.tap(9);              // 7: met, 8: zonder
b.dn(8);b.tap(23);b.up(8);b.tap(20);        // 9-10: zonder, met tie, 11: rust
b.dn(4);b.tap(21);b.up(4);                  // 12: zonder, slide
for(let i=13;i<=16;i++){b.dn(6);fx();b.up(6)}
b.tap(2);b.ms(60);
console.log('patroon',''+b.pat(),'lfo',''+b.e.mem_read(0x20001ac0,8));
midi(b);b.dn(1);fine(75);b.setKey(1,0);fine(60);
const m=[],seg=[];let cur=[],prev=step();for(let i=0;i<4600;i++){if(i%500==0)m.push(...midi(b));fine(1);const s=step();if(s!=prev){seg.push({s:prev,v:cur});cur=[];prev=s}cur.push(pwm()-lo)}
const full=seg.slice(1),L=full.reduce((a,y)=>a+y.v.length,0)/full.length,mid=full.map((y,i)=>({i,s:y.s%16,v:y.v[y.v.length>>1]}));
const on=mid.filter(y=>y.v>2);let best=1e9,at=0;
for(let ph=0;ph<32;ph+=.05){let e=0;for(const{i,v}of on){const q=((i+.5+ph)%32)/32,t=q<.5?2*q:2-2*q;e=Math.max(e,Math.abs(v-t*amp))}if(e<best){best=e;at=ph}}
console.log(mid.map(y=>y.s+':'+y.v).join(' '));
ok(full.length>=32&&on.length>=full.length*.45,`${on.length} van ${full.length} steps met LFO, step ${L.toFixed(0)} ms`);
ok(best<amp*.06,'een golf van 32 steps over ties, rusten en slides, afwijking '+(100*best/amp).toFixed(1)+'%');
b.dn(1);b.ms(80);b.up(1);b.ms(80);m.push(...midi(b));ok(m.length>300&&!hang(m),'geen hangende noten');
finish(b);
