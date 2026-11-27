const {PawEngine}=require('../engine.js');const {INIT,FACTORY}=require('../presets.js');
function rms(ov,sync,note=57){const e=new PawEngine(48000);const p=Object.assign({},INIT,FACTORY[0][3],ov);for(const k in p)e.set(k,p[k]);e.set('sync',sync);e.set('lfoAmt',0);e.set('drift',0);
 for(const k of e.smoothKeys)e.S[k]=e.P[k];e.keyOn(note,0.85);const L=new Float32Array(128),R=new Float32Array(128);let s=0,n=0;
 for(let b=0;b<375*3;b++){e.render(L,R,128);if(b>375)for(let i=0;i<128;i++){s+=L[i]*L[i];n++;}}return 10*Math.log10(s/n);}
for(const [name,ov] of [['Velvet preset (A saw + B pulse, B +7 ct)',{}],['Osc A only',{mixB:0}],['Osc B only',{mixA:0}],['A only, filter open',{mixB:0,cutoff:1,envAmt:0}],['A+B, B fine 0',{bFine:0}],['A+B, A +7 st',{aFreq:7}]])
 console.log(name.padEnd(42),'off',rms(ov,0).toFixed(1),' on',rms(ov,1).toFixed(1),' diff',(rms(ov,1)-rms(ov,0)).toFixed(1),'dB');
