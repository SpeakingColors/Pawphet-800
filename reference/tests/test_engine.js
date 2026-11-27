const {PawEngine}=require('../engine.js');
function run(os,notes,secs,setup){const sr=48000;const e=new PawEngine(sr);e.set('os',os);if(setup)setup(e);
 notes.forEach(n=>e.keyOn(n,0.9));const L=new Float32Array(128),R=new Float32Array(128);let pk=0,nan=0,maxStep=0,prev=0,rms=0,cnt=0;
 const t0=process.hrtime.bigint();const blocks=Math.round(secs*sr/128);
 for(let b=0;b<blocks;b++){if(b===Math.round(blocks*0.7))notes.forEach(n=>e.keyOff(n));e.render(L,R,128);
  for(let i=0;i<128;i++){const x=L[i];if(!isFinite(x))nan++;pk=Math.max(pk,Math.abs(x));rms+=x*x;cnt++;maxStep=Math.max(maxStep,Math.abs(x-prev));prev=x;}}
 const ms=Number(process.hrtime.bigint()-t0)/1e6;
 return {os,voices:notes.length,peak:+(20*Math.log10(pk)).toFixed(1),rmsDb:+(10*Math.log10(rms/cnt)).toFixed(1),nan,cpuPct:+(ms/(secs*1000)*100).toFixed(1)};}
console.log(run(4,[60],2));
console.log(run(4,[48,55,60,64,67,71,74,79],2));
console.log(run(2,[48,55,60,64,67,71,74,79],2));
const big=[];for(let i=0;i<32;i++)big.push(36+i*2);
console.log('32 voices',run(4,big,2));
const b64=[];for(let i=0;i<64;i++)b64.push(30+i);
console.log('64 voices',run(4,b64,2,e=>e.set('poly',64)));
console.log('max res + polymod + sync',run(4,[48,60,72],2,e=>{e.set('res',1);e.set('sync',1);e.set('pmOscB',1);e.set('pmFenv',1);e.set('cutoff',0.9);}));
console.log('unison 16',run(4,[45],2,e=>{e.set('vmode',4);e.set('uniVoices',16);}));
