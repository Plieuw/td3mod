import {boot,midi,BASE} from './bord.mjs'; import fs from 'fs';
const ee=fs.readFileSync(BASE+'/traces/boot_eeprom.bin'); let f=0,n=0; const ok=(c,m)=>{n++;if(!c){f++;console.log('FAIL',m)}};
const t=Date.now(); const b=await boot(process.argv[2]||'build/patched.bin',{ee}); console.log('boot',b.bootU,'units',(Date.now()-t)/1000,'s MO',b.r8(0x2000056c),'mode',b.r8(0x200003d4),'pwm',b.pwm().toString(16),'sp ok');
const base=b.pwm(); ok(b.r8(0x2000056c)==1,'mo'); ok(base==0xfbf,'base');
midi(b); b.tap(2); ok(b.r8(0x20000364)==1,'pitch mode');
b.tap(4); let p=b.pat(); ok(p[0x32]==1&&p[1]==0x18&&p[0x34]==1,'note1 '+p.join()); console.log(midi(b));
b.dn(8);b.tap(18);b.tap(19);b.tap(21);console.log('leds',b.ledWord.toString(16),b.u32(0x20000398).toString(16),b.u32(0x20000394).toString(16));b.dn(3);b.tap(16);ok(b.pwm()==0xfbf+Math.floor((0x1a3f-0xfbf)*80/127),'pwm80 '+b.pwm());b.up(3);b.tap(23);b.tap(23);b.up(8);b.ms(500); /* de noot klinkt zijn 3 steps uit */
p=b.pat(); ok(p[2]==40&&p[0x12]==1&&p[0x22]==1&&p[0x32]==4&&b.cut()[1]==13,'note2 '+p.join()+' '+b.cut()); ok(b.pwm()==base,'pwm back'); console.log(midi(b));
ok(b.r8(0x20000364)==1,'still pitch');
b.tap(20); ok(b.pat()[0x32]==5&&(b.pat()[0x36]&16),'rest');
b.dn(9);b.tap(17);b.tap(23);b.up(9); p=b.pat(); ok(p[3]==17&&p[0x32]==7&&!(p[0x34]&64)&&!(p[0x36]&64),'legato '+p.join());
b.dn(20);b.ms(430);ok(b.pat()[0x23]==1&&b.pat()[0x32]==7,'TIME lang = slide op laatste noot');b.up(20);ok(b.pat()[0x32]==7,'geen extra step');b.dn(20);b.ms(430);b.up(20);ok(b.pat()[0x23]==0,'TIME lang nogmaals = slide uit');
b.tap(4); b.tap(22); ok(b.pat()[0x32]==7,'undo');
b.dn(13);b.dn(3);b.tap(6);b.up(13);b.up(3); ok(b.pat()[0x32]==8&&b.cut()[3]==3&&b.r8(0x20000364)==1,'fn after');
b.tap(9);b.dn(3);b.dn(11);ok(b.pwm()>base,'cutoff hoorbaar na loslaten');b.up(11);b.up(3);ok(b.r8(0x20000364)==1&&b.pat()[0x32]==9&&b.cut()[4]==8&&b.pwm()==base&&!((b.gpio[1].octl>>5)&1),'FUNCTION+toets na loslaten '+b.cut());
b.dn(3);b.tap(18);b.up(3);ok(b.cut()[4]==9&&b.r8(0x20000364)==1,'FUNCTION+UP na loslaten');b.tap(3);b.tap(11);ok(b.r8(0x20000364)==1&&b.pat()[0x32]==10,'los FUNCTION blijft in pitch');
b.tap(22);
const keep=b.pat(),kc=b.cut(); b.tap(2); ok(b.r8(0x20000364)==0,'left'); ok(b.r8(0x20000408)==0,'saved');
ok(keep.every((x,i)=>b.eeprom[i]==x),'eeprom'); console.log('tail',[...b.eeprom.slice(56,64)].map(x=>x.toString(16)).join(' '));
b.tap(6); ok(b.cut().every(x=>x==15||x==0),'other pat'); b.tap(4); ok(''+b.cut()==''+kc&&''+b.pat()==''+keep,'reload');
midi(b); const seen=new Set; b.dn(1); b.ms(100); b.up(1); for(let i=0;i<400;i++){b.ms(5);seen.add(b.pwm())} console.log(midi(b).slice(0,14).join(' | ')); console.log('pwm values',[...seen]);
ok(b.r8(0x20000428)==1,'playing'); b.dn(1);b.ms(100);b.up(1); ok(b.r8(0x20000428)==0&&b.pwm()==base,'stop');
b.tap(20);b.ms(400); ok(b.r8(0x20000364)==2,'time mode '+b.r8(0x20000364)); b.tap(3); ok(b.r8(0x20000364)==0,'normal');
// START straight from step entry
b.tap(2);b.tap(4);b.tap(8);b.dn(1);b.ms(120);b.up(1);b.ms(400); ok(b.r8(0x20000428)==1&&b.pat()[0x32]==2,'start from entry'); b.dn(1);b.ms(100);b.up(1);
fs.writeFileSync('build/ee1.bin',b.eeprom);
// tie en rust: met noot ingedrukt een tie, zonder noot een rust, op TIME MODE en op WRITE/NEXT
b.ms(100);b.tap(2);b.dn(4);b.tap(20);b.tap(23);b.up(4);b.tap(23);b.tap(8);b.tap(20);p=b.pat();
ok(p[0x32]==6&&p[0x34]==0x11&&(p[0x36]&0x3f)==0x28&&p[1]==0x18&&p[2]==28,'tie/rust: noot, tie, tie, rust, noot, rust '+p.join());
b.dn(9);b.dn(20);b.ms(430);b.up(20);b.up(9);p=b.pat();ok(p[0x32]==8&&p[0x23]==0&&!(p[0x36]&0xc0),'TIME lang met noot vast: ook een tie, geen slide');
for(let i=0;i<9;i++)b.tap(23);ok(b.pat()[0x32]==16,'niet verder dan 16 steps');b.tap(2);
console.log(n,'checks',f,'failed',(Date.now()-t)/1000,'s');
process.exit(f?1:0);
