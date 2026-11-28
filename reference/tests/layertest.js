const {PawEngine}=require('../engine.js');const {INIT,FACTORY}=require('../presets.js');
function run(setup,notes,secs){const e=new PawEngine(48000);const p=Object.assign({},INIT,FACTORY[32][3]);for(const k in p)e.set(k,p[k]);e.set('poly',32);setup(e);for(const k of e.smoothKeys)e.S[k]=e.P[k];
 notes.forEach(n=>e.keyOn(n,0.85));const L=new Float32Array(128),R=new Float32Array(128);let s=0,c=0,pk=0,nan=0;const t0=process.hrtime.bigint();const B=Math.round(secs*375);
 for(let b=0;b<B;b++){e.render(L,R,128);if(b>100)for(let i=0;i<128;i++){const x=L[i];if(!isFinite(x))nan++;pk=Math.max(pk,Math.abs(x));s+=x*x+R[i]*R[i];c+=2;}}
 const ms=Number(process.hrtime.bigint()-t0)/1e6;return {rms:+(10*Math.log10(s/c)).toFixed(1),pk:+(20*Math.log10(pk)).toFixed(1),nan,cpu:+(ms/(secs*1000)*100).toFixed(1),voices:e.voices.filter(v=>v.on).length};}
const ch=[57,60,64,69];
console.log('stack4 layers1',run(e=>{e.set('vmode',4);e.set('uniVoices',4);e.set('layers',1)},ch,2));
console.log('stack4 layers2',run(e=>{e.set('vmode',4);e.set('uniVoices',4);e.set('layers',2)},ch,2));
console.log('stack4 layers4',run(e=>{e.set('vmode',4);e.set('uniVoices',4);e.set('layers',4)},ch,2));
console.log('stack4 layers4 +oct+sub',run(e=>{e.set('vmode',4);e.set('uniVoices',4);e.set('layers',4);e.set('layerOct',1);e.set('layerSub',1)},ch,2));
console.log('stack8 layers4 (32v)',run(e=>{e.set('vmode',4);e.set('uniVoices',8);e.set('layers',4)},[57,64,69,72],2));
console.log('poly layers4',run(e=>{e.set('vmode',0);e.set('layers',4)},ch,2));
console.log('sync+layers',run(e=>{e.set('vmode',0);e.set('sync',1);e.set('layers',4)},ch,2));
console.log('unison8 layers4',run(e=>{e.set('vmode',3);e.set('uniVoices',8);e.set('layers',4)},[45],2));
