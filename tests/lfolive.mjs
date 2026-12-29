// LFO live: DOWN + UP + C# vasthouden tijdens het afspelen
import {boot,midi,hang,ok,finish} from './bord.mjs';
const b=await boot(),{fine}=b;
const T0=b.timers[0x40012c00],pwm=()=>T0.chcv[0],lo=pwm(),amp=(0x1a3f-lo)*43/127;
const step=()=>b.u32(0x20000420);
const FN=k=>{b.dn(3);b.tap(k);b.up(3)},play=()=>{b.dn(1);fine(75);b.setKey(1,0)},stop=()=>{b.dn(1);b.ms(80);b.up(1);b.ms(80)};
const rec=ms=>{const r=[];for(let i=0;i<ms;i++){fine(1);r.push({v:pwm()-lo,s:step()})}return r};
b.tap(2);for(const k of [4,6,8,9])b.tap(k);b.tap(2);b.ms(60);const pat=''+b.pat(),ee=''+b.eeprom;midi(b);play();
ok(rec(300).every(y=>Math.abs(y.v)<2),'zonder live LFO: vast filter');while(step()%16)fine(1);rec(500);
b.dn(18);b.dn(17);b.setKey(5,1);fine(40);let r=rec(900);const hi=r.slice(0,700).map(y=>y.v);
ok(Math.max(...r.map(y=>y.v))>amp*.85&&Math.min(...hi)>amp*.2,'DOWN + UP + C#: loopt meteen en valt niet terug bij een nieuwe noot, '+Math.min(...hi)+'..'+Math.max(...r.map(y=>y.v)));
let j=0;for(let i=1;i<r.length;i++)j=Math.max(j,Math.abs(r[i].v-r[i-1].v));ok(j<amp*.05,'geen sprongen, grootste '+j);
b.setKey(18,0);b.setKey(17,0);fine(100);ok(pwm()-lo>2,'beide modifiers loslaten mag, de toets telt');b.setKey(5,0);fine(45);ok(rec(500).every(y=>Math.abs(y.v)<2),'C# los: filter meteen terug en vast');
// samen met een subdivision; elke toets stopt alleen zijn eigen effect
const ring=()=>!!(b.timers[0x40014400].ctl0&1),any=(f,ms=400)=>{let q=0;for(let i=0;i<ms;i++){fine(1);q|=f()}return !!q};
b.dn(18);b.setKey(11,1);fine(40);b.dn(17);b.setKey(5,1);fine(40);b.setKey(17,0);fine(20);ok(any(ring)&&any(()=>pwm()-lo>3),'UP + G en C# samen');b.setKey(11,0);fine(45);ok(!any(ring)&&any(()=>pwm()-lo>3),'G los: ring stopt, LFO blijft');
b.setKey(11,1);fine(40);b.setKey(5,0);fine(45);ok(any(ring)&&!any(()=>pwm()-lo>2),'C# los: LFO stopt, ring blijft');b.setKey(11,0);b.setKey(18,0);fine(45);ok(!any(ring),'alles uit');
b.dn(17);b.setKey(5,1);fine(40);ok(any(()=>T0.car!=6719)&&!any(()=>T0.chcv[0]/(T0.car+1)-lo/6720>.004),'DOWN + C# blijft een effect, geen LFO');b.setKey(5,0);b.setKey(17,0);fine(40);
stop();ok(''+b.pat()==pat&&''+b.eeprom==ee,'patroon en opslag ongewijzigd');ok(!hang(midi(b)),'geen hangende noten na live LFO');
finish(b);
