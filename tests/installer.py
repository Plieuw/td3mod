#!/usr/bin/env python3
"""Test de webinstaller met een nagebootste TD-3 (geen echt apparaat).
Nodig: pip install playwright. Gebruik: python3 tests/installer.py officiele.syx"""
import json,pathlib,sys
from playwright.sync_api import sync_playwright
R=pathlib.Path(__file__).resolve().parent.parent; SYX=sys.argv[1]
MOCK='''window.TEST_TIMES={ack:250,head:300,gone:600,back:1200,settle:60,ver:120};
(()=>{const C=%s,H=[0xf0,0,0x20,0x32,0,1,0x0a],S=window.sim={mode:'app',got:[],img:[],size:0,next:0,enter:0,flashed:null,bad:[]};
let gen=0;const acc={inputs:new Map,outputs:new Map,onstatechange:null};window.simAcc=acc;
const mk=(loader)=>{gen++;const same=C.sameId,id=same?'1':String(gen),name=loader?(C.loaderName||'TD-3'):'TD-3-MO';
 const i={id:'i'+id,name,state:'connected',onmidimessage:null,open:async()=>{}},o={id:'o'+id,name,state:'connected',open:async()=>{},send:d=>{if(o.state!='connected')throw new Error('InvalidState');rx([...d])}};
 acc.inputs.set(i.id,i);acc.outputs.set(o.id,o);S.i=i;S.o=o;acc.onstatechange&&acc.onstatechange({})};
const drop=()=>{for(const p of[S.i,S.o])p.state='disconnected';acc.inputs.delete(S.i.id);acc.outputs.delete(S.o.id);acc.onstatechange&&acc.onstatechange({})};
const reboot=l=>{drop();setTimeout(()=>{S.mode=l?'loader':'app';mk(l)},150)};
const tx=(...b)=>setTimeout(()=>S.i.onmidimessage&&S.i.onmidimessage({data:Uint8Array.from([...H,...b,0xf7])}),2);
function rx(d){S.got.push(d.slice(7,11));const c=d[7];
 if(S.mode=='app'){if(c==4)tx(5,0x50,0x30,0x44,0x54,0x44,0);if(c==8)tx(9,0,1,3,7);if(c==3&&d[8]==0x30){S.enter++;if(!C.noEnter)setTimeout(()=>reboot(true),20)}return}
 if(c==10){S.size=d[9]|d[10]<<7|d[11]<<14|d[12]<<21;S.sum=d[13]|d[14]<<7|d[15]<<14|d[16]<<21;S.img=[];S.next=0;S.busy=0;return tx(1,0,0)}
 if(c==11){const n=d[9]|d[10]<<7;if(S.busy)S.bad.push('te snel '+n);if(n!=S.next)S.bad.push('volgorde '+n);
  if(C.fail&&C.fail.at==n&&!S.failed){S.failed=1;if(C.fail.how=='nack')return tx(1,0,1);if(C.fail.how=='unplug')return drop();return}
  S.next=n+1;S.busy=1;for(let i=13;i<d.length-1;i+=2)S.img.push(((d[i]>>2&15)<<4)|(d[i+1]>>2&15));setTimeout(()=>{S.busy=0},1);
  const last=S.img.length>=S.size;if(last){S.ok=S.img.length==S.size&&S.img.reduce((a,b)=>a+b,0)==S.sum;S.flashed=S.img;}
  if(!(last&&C.noLastAck))tx(1,0,0);if(last&&S.ok)setTimeout(()=>reboot(false),30)}}
if(C.start=='loader'){S.mode='loader';mk(true)}else mk(false);
navigator.requestMIDIAccess=async()=>acc;})();'''
img=(R/'build/patched.bin').read_bytes(); fails=0
def ok(c,m):
    global fails
    print(('ok   ' if c else 'FOUT ')+m); fails+=not c
with sync_playwright() as p:
    b=p.chromium.launch()
    def run(name,cfg,v='p',resume=False,before=None):
        g=b.new_page(viewport={'width':1000,'height':900}); err=[]; g.on('pageerror',lambda e:err.append(str(e)))
        g.add_init_script(MOCK%json.dumps(cfg)); g.goto((R/'build/TD-3-MO-plieuwski-installer.html').as_uri())
        g.set_input_files('#f',SYX); g.check(f'[name=v][value={v}]'); g.click('#c'); g.wait_for_timeout(500); g.check('#ok')
        if before: before(g)
        g.click('#re' if resume else '#go'); done(g); ok(not err,name+': geen scriptfouten '+str(err)); return g
    def done(g): g.wait_for_timeout(200); g.wait_for_function("document.querySelector('#f').disabled===false",timeout=60000)
    S=lambda g:g.evaluate('({e:sim.enter,ok:sim.ok,bad:sim.bad,img:sim.flashed,mode:sim.mode})'); M=lambda g:g.inner_text('#ms')
    off=None
    for nm,cfg in (('normaal',{}),('zelfde poortnummer',{'sameId':True}),('andere poortnaam',{'loaderName':'USB MIDI'}),('laatste blok zonder antwoord',{'noLastAck':True})):
        g=run(nm,cfg); s=S(g); ok(s['ok'] and bytes(s['img'])==img and not s['bad'] and s['mode']=='app',nm+': juiste firmware geschreven '+str(s['bad'][:2])); ok(M(g).startswith('Klaar'),nm+': '+M(g))
    g=run('gewone 1.3.7',{},v='o'); s=S(g); import zlib; ok(s['ok'] and len(s['img'])==45764,'gewone 1.3.7 geschreven')
    for how in ('nack','stil'):
        g=run('fout '+how,{'fail':{'at':50,'how':how}}); s=S(g); ok(not s['ok'] and 'niet uit' in M(g),how+': gestopt: '+M(g)); g.click('#re'); done(g); s=S(g); ok(s['ok'] and bytes(s['img'])==img,how+': herstart vanaf het begin lukt')
    g=run('kabel los',{'fail':{'at':80,'how':'unplug'}}); ok('niet uit' in M(g),'kabel los: '+M(g))
    g=run('geen updatemodus',{'noEnter':True}); s=S(g); ok(s['img'] is None and 'niets overschreven' in M(g),'geen updatemodus: '+M(g))
    g=run('al in updatemodus',{'start':'loader'},resume=True); s=S(g); ok(s['ok'] and s['e']==0,'hervatten zonder nieuw updatecommando')
    def cc(g):
        g.click('#cc summary')
        for v in (74,50,69): g.uncheck(f'[name=cc][value="{v}"]')
        g.check('[name=cc][value="235"]'); g.check('[name=cc][value="40"]'); g.fill('#cx','16'); g.evaluate("()=>{const e=document.querySelector('#cb');e.value=30;e.dispatchEvent(new Event('input'))}")
    g=run('eigen CC-keuze',{},before=cc); s=S(g); w=bytearray(img); o=json.loads((R/'build/patch.json').read_text())['cc']; w[o:o+9]=bytes([30,235,40,16]+[255]*5); ok(s['ok'] and bytes(s['img'])==bytes(w),'CC-keuze staat goed in de firmware'); g.screenshot(path=str(R/'build/installer-cc.png'),full_page=True)
    g=b.new_page(); g.add_init_script(MOCK%'{}'); g.goto((R/'build/TD-3-MO-plieuwski-installer.html').as_uri()); g.set_input_files('#f',__file__); g.wait_for_timeout(200); g.click('#c'); g.wait_for_timeout(300); g.check('#ok'); ok(g.is_disabled('#go'),'verkeerd bestand geweigerd')
    g.set_viewport_size({'width':390,'height':800}); ok(g.evaluate('document.documentElement.scrollWidth')<=390,'past op telefoon'); g.screenshot(path=str(R/'build/installer.png'),full_page=True)
print(fails,'fouten'); sys.exit(fails>0)
