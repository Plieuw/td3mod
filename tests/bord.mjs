import fs from 'fs'; import {createRequire} from 'module'; import path from 'path'; import {pathToFileURL} from 'url';
export const RE=path.resolve(process.env.TD3_RE||'extern/td3-re'),BASE=path.resolve(process.env.TD3_BASE||'extern/td3-base');
fs.mkdirSync('build',{recursive:true}); if(!fs.existsSync('build/unicorn_arm.cjs'))fs.copyFileSync(RE+'/web/unicorn_arm.js','build/unicorn_arm.cjs');
export const {TD3Board}=await import(pathToFileURL(RE+'/emu/td3emu.mjs'));
export const MU=createRequire(import.meta.url)(path.resolve('build/unicorn_arm.cjs')); export const U=84000;
export async function boot(img,{mo=1,ee=null,mode=0x200,group=0xe00}={}){
 const b=new TD3Board(await MU()); b.init(typeof img=='string'?fs.readFileSync(img):img);
 if(ee)b.eeprom=new Uint8Array(ee); if(mo){const g=b.gpioIstat.bind(b);b.gpioIstat=i=>i==1?(g(i)&~0x8000)>>>0:g(i)}
 // een patroonwissel leest ruim 100 bytes via I2C in een interrupt: meer instructies dan de standaardgrens van 500000
 {const es=b.e.emu_start.bind(b.e);b.e.emu_start=(a,u,ms,n)=>es(a,u,ms,n===500000?700000:n)}
 b.adcChannels=[1960,group,mode]; b.ms=n=>{for(let i=0;i<n*2;i++)if(!b.runCycles(U))throw new Error(b.lastError+' pc '+b.pc().toString(16))};
 b.r8=a=>b.e.mem_read(a,1)[0]; b.pat=()=>[...b.e.mem_read(0x20000d54,0x38)]; b.cut=()=>[...b.e.mem_read(0x20001a40,8)].flatMap(x=>[x&15,x>>4]);
 b.pwm=()=>b.timers[0x40012c00].chcv[0]; b.dn=k=>{b.setKey(k,1);b.ms(35)}; b.up=k=>{b.setKey(k,0);b.ms(35)}; b.tap=k=>{b.dn(k);b.up(k)};
 b.ms(3400); b.bootU=5000; return b}
export const midi=b=>{const o=[];let m=[];for(const x of b.midiTx){if(x>=0xf8)continue;if(x&128)m=[x];else m.push(x);if(m.length==3){o.push(m.map(x=>x.toString(16)).join(' '));m=[]}}b.midiTx.length=0;return o};
