import fs from 'fs'; import {boot,midi,ok,finish} from './bord.mjs';
const t=Date.now(); const b=await boot(process.argv[2]); console.log('boot',b.bootU,'units',(Date.now()-t)/1000,'s MO',b.r8(0x2000056c),'mode',b.r8(0x200003d4),'pwm',b.pwm().toString(16),'sp ok');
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
// tie en rust: met noot ingedrukt een tie op TIME/NEXT, zonder noot een rust op TIME
b.ms(100);b.tap(2);b.dn(4);b.tap(20);b.tap(23);b.up(4);b.tap(20);b.tap(8);b.tap(20);p=b.pat();
ok(p[0x32]==6&&p[0x34]==0x11&&(p[0x36]&0x3f)==0x28&&p[1]==0x18&&p[2]==28,'tie/rust: noot, tie, tie, rust, noot, rust '+p.join());
b.dn(9);b.dn(20);b.ms(430);b.up(20);b.up(9);p=b.pat();ok(p[0x32]==8&&p[0x23]==0&&!(p[0x36]&0xc0),'TIME lang met noot vast: ook een tie, geen slide');
for(let i=0;i<9;i++)b.tap(23);ok(b.pat()[0x32]==16,'niet verder dan 16 steps');b.tap(2);

// NEXT clone: each note has independent pitch/accent/slide and packed extension values.
// Begin a new pattern; add a source note with several different FX and a tie.
b.tap(2);b.dn(8);b.tap(18);b.tap(19);b.tap(21);
b.dn(3);b.tap(10);b.tap(21);b.tap(19);b.up(3);
b.dn(18);b.tap(9);b.up(18);b.dn(17);b.tap(7);b.up(17);
b.dn(17);b.dn(18);b.up(18);b.up(17);
b.dn(19);b.tap(6);b.up(19);b.dn(21);b.tap(6);b.up(21);
b.tap(23);b.up(8);
const packed=(addr,n,w)=>b.r8(addr+((n*w)>>3))>>((n*w)&7)&((1<<w)-1);
const attrs=n=>{const p=b.pat();return [p[1+n],p[0x11+n],p[0x21+n],b.cut()[n],
  packed(0x20001aa0,n,4),packed(0x20001aa8,n,4),packed(0x20001ab0,n,2),
  packed(0x20001ab6,n,1),packed(0x20001ab8,n,4),packed(0x20001ac0,n,2)]};
const source=attrs(0);
ok(b.pat()[0x32]==2&&source.slice(3).every(x=>x>0),'source has all per-note extensions '+source);
midi(b);b.tap(23);
ok(b.pat()[0x32]==3&&(b.pat()[0x34]&7)==5&&''+attrs(1)==''+source,'NEXT adds one independent note with every FX '+attrs(1));
ok(midi(b).some(x=>x.startsWith('90 ')),'NEXT previews the cloned note');
// Filter and clock FX of the clone can be changed without touching the source.
b.dn(3);b.tap(4);b.up(3);b.dn(17);b.tap(8);b.up(17);
const clone=attrs(1);
ok(''+attrs(0)==''+source&&clone[3]==1&&clone[5]==4,'edits only affect clone '+clone);
b.tap(23);ok(b.pat()[0x32]==4&&''+attrs(2)==''+clone,'NEXT copies the edited clone, not the original');
b.tap(22);ok(b.pat()[0x32]==3&&''+attrs(1)==''+clone,'BACK removes only last copy');
b.tap(20);ok(b.pat()[0x32]==4&&(b.pat()[0x36]&8),'TIME remains rest');
b.tap(23);ok(b.pat()[0x32]==5&&''+attrs(2)==''+clone,'NEXT after a rest copies last actual note');
const duplicatePat=''+b.pat();b.tap(2);b.tap(6);b.tap(4);
ok(''+b.pat()==duplicatePat&&''+attrs(0)==''+source&&''+attrs(1)==''+clone&&''+attrs(2)==''+clone,'NEXT copies survive EEPROM reload');

// Playback keyboard LEDs: discrete pitch, tie, rest, high C and momentary FX priority.
b.tap(2);b.tap(8);b.dn(11);b.tap(23);b.up(11);b.tap(20);b.tap(16);b.tap(6);b.tap(2);
const km=0x7ffc00, keys=()=>b.u32(0x20000398)&km, stock=keys();
const ledOf=k=>0x400000>>(k-4), wanted=[ledOf(8),ledOf(11),ledOf(11),0,ledOf(16),ledOf(6)];
const active=()=>((b.u32(0x20000420)+5)%6);
b.dn(1);b.ms(80);b.up(1);let prev=-1,age=0;const found=Array.from({length:6},()=>new Set());
for(let i=0;i<240;i++){b.ms(5);const p=active();if(p!=prev){prev=p;age=0}if(++age>=4)found[p].add(keys())}
ok(found.every((a,i)=>a.size==1&&a.has(wanted[i])),'PLAY LEDs show notes, ties and rests '+found.map(a=>[...a].map(x=>x.toString(16))));
b.dn(18);b.dn(9);b.ms(60);ok(keys()==ledOf(9),'held UP FX overrides pitch LED');b.up(9);b.up(18);
{const p=active();for(let i=0;i<200&&active()==p;i++)b.ms(5);b.ms(25);ok(keys()==wanted[active()],'normal note LED returns after FX release')}
b.dn(1);b.ms(80);b.up(1);b.ms(35);
ok(!b.u32(0x20000428)&&keys()==stock,'STOP restores stock keyboard LEDs');
finish();
