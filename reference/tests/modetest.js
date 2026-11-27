const {PawEngine}=require('../engine.js');const {INIT,FACTORY}=require('../presets.js');
function mk(vm,extra){const e=new PawEngine(48000);const p=Object.assign({},INIT,FACTORY[0][3]);for(const k in p)e.set(k,p[k]);e.set('vmode',vm);e.set('poly',32);if(extra)for(const k in extra)e.set(k,extra[k]);for(const k of e.smoothKeys)e.S[k]=e.P[k];return e;}
function run(e,blocks){const L=new Float32Array(128),R=new Float32Array(128);let s=0,c=0,nan=0,pk=0;for(let b=0;b<blocks;b++){e.render(L,R,128);for(let i=0;i<128;i++){const x=L[i],y=R[i];if(!isFinite(x)||!isFinite(y))nan++;pk=Math.max(pk,Math.abs(x),Math.abs(y));s+=x*x+y*y;c+=2;}}return {db:+(10*Math.log10(s/c+1e-20)).toFixed(1),pk:+(20*Math.log10(pk+1e-9)).toFixed(1),nan,act:e.voices.filter(v=>v.on&&!v.steal).length};}
const chord=[57,60,64,69];
for(const [name,vm,x] of [['POLY',0],['MONO',1],['LEGATO',2],['UNISON 6',3,{uniVoices:6}],['STACK 2x',4,{uniVoices:2}],['STACK 4x',4,{uniVoices:4}],['STACK 8x',4,{uniVoices:8}],['CHORD',5]]){
 const e=mk(vm,x);chord.forEach(n=>e.keyOn(n,0.85));console.log(name.padEnd(10),run(e,375*2));}
// mono fallback: hold 60, add 64, release 64 -> back to 60
let e=mk(1);e.keyOn(60,.85);run(e,100);e.keyOn(64,.85);run(e,100);console.log('mono key after 64:',e.monoKey);e.keyOff(64);console.log('mono key after release 64:',e.monoKey,'voices',e.voices.filter(v=>v.on&&v.gate).map(v=>v.note));
// release 60 -> all gates off
e.keyOff(60);console.log('gates after all released:',e.voices.filter(v=>v.on&&v.gate).length);
// legato: no env retrigger
e=mk(2);e.keyOn(60,.85);run(e,400);const v0=e.voices.find(v=>v.on&&v.gate);const ae=v0.ae,ast=v0.ast;e.keyOn(67,.85);console.log('legato: note',v0.note,'ast kept',v0.ast===ast||v0.ast>0,'voices',e.voices.filter(v=>v.on).length);
// stack voice use
e=mk(4,{uniVoices:8,poly:32});chord.forEach(n=>e.keyOn(n,.85));console.log('stack 8x chord voices used:',e.voices.filter(v=>v.on&&!v.steal).length);
// stack steal: 6 notes at 8x on poly 32
e=mk(4,{uniVoices:8,poly:32});[48,52,55,59,62,66].forEach(n=>e.keyOn(n,.85));console.log('6 notes 8x poly32',run(e,400),'notes alive keys',[...new Set(e.voices.filter(v=>v.on&&!v.steal).map(v=>v.key))].join(','));
