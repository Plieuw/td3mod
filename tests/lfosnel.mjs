// LFO per noot: elke noot een andere snelheid, de golf gaat verder waar hij was
import {boot,midi,hang,ok,finish} from './bord.mjs';
const b=await boot(),{fine}=b;
const T0=b.timers[0x40012c00],pwm=()=>T0.chcv[0],lo=pwm(),amp=(0x1a3f-lo)*43/127;
const lf=()=>[...b.e.mem_read(0x20001ac0,8)],dp=()=>[...b.e.mem_read(0x20001ac8,8)],step=()=>b.u32(0x20000420);
const FN=k=>{b.dn(3);b.tap(k);b.up(3)},SPEED=k=>{b.dn(3);b.dn(19);b.tap(k);b.up(19);b.up(3)},DEPTH=k=>{b.dn(3);b.dn(20);b.tap(k);b.up(20);b.up(3)},play=()=>{b.dn(1);fine(75);b.setKey(1,0)},stop=()=>{b.dn(1);b.ms(80);b.up(1);b.ms(80)};
const rec=ms=>{const r=[];for(let i=0;i<ms;i++){fine(1);r.push({v:pwm()-lo,s:step()})}return r};
b.tap(2);for(const [n,k] of [[4,7],[6,12],[8,9],[9,15],[11,6],[13,14],[15,11],[16,8]]){b.tap(n);SPEED(k);DEPTH(16)}b.tap(2);b.ms(60);
midi(b);play();rec(200);const m=midi(b);{const r=rec(1100);m.push(...midi(b)); /* de emulator bewaart 2048 bytes */ r.push(...rec(1100));m.push(...midi(b));let j=0,hi=0,min=1e9;for(let i=1;i<r.length;i++){j=Math.max(j,Math.abs(r[i].v-r[i-1].v));hi=Math.max(hi,r[i].v);min=Math.min(min,r[i].v)}
const full=(0x1a3f-lo)*80/127;ok(hi>full*.9&&min<full*.15&&j<full*.06,`acht snelheden na elkaar zonder sprong: ${min}..${hi}, grootste stap ${j}`)}stop();
m.push(...midi(b));ok(m.at(-1)&&m.length>300&&!hang(m),'geen hangende noten');
finish(b);
