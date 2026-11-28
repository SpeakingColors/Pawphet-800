const {PawEngine}=require('../engine.js');const {INIT}=require('../presets.js');
function go(poly,U,layers,notes,secs){const e=new PawEngine(48000);const p=Object.assign({},INIT,{vmode:U>1?4:0,uniVoices:U,layers});for(const k in p)e.set(k,p[k]);e.set('os',globalThis.OS||4);e.set('poly',poly);for(const k of e.smoothKeys)e.S[k]=e.P[k];
 notes.forEach(n=>e.keyOn(n,0.85));const L=new Float32Array(128),R=new Float32Array(128);let pk=0,nan=0;const t0=process.hrtime.bigint();const B=Math.round(secs*375);
 for(let b=0;b<B;b++){e.render(L,R,128);for(let i=0;i<128;i++){if(!isFinite(L[i])||!isFinite(R[i]))nan++;pk=Math.max(pk,Math.abs(L[i]),Math.abs(R[i]));}}
 const cpu=Number(process.hrtime.bigint()-t0)/1e6/(secs*1000)*100;return {poly,U,layers,notes:notes.length,active:e.voices.filter(v=>v.on&&!v.steal).length,pkdB:+(20*Math.log10(pk)).toFixed(1),nan,cpu:+cpu.toFixed(0)};}
const ch=n=>Array.from({length:n},(_,i)=>45+i*2);
console.log(JSON.stringify(go(128,1,1,ch(20),1)));
console.log(JSON.stringify(go(256,1,1,ch(40),1)));
console.log(JSON.stringify(go(128,8,4,ch(16),1)));
console.log(JSON.stringify(go(256,16,4,ch(16),1)));
console.log(JSON.stringify(go(256,16,4,ch(4),1)));
console.log(JSON.stringify(go(64,16,4,ch(6),1)));
console.log("ECO 2x:");globalThis.OS=2;console.log(JSON.stringify(go(256,16,4,ch(4),1)));console.log(JSON.stringify(go(64,8,4,ch(8),1)));globalThis.OS=4;console.log("HQ 8x chord of 4:");console.log(JSON.stringify(go(64,8,4,ch(4),1)));
