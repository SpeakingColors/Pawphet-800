const {PawEngine}=require('../engine.js');const {INIT,FACTORY}=require('../presets.js');
const out=[];
for(const [name,cat,demo,ov] of FACTORY){const e=new PawEngine(48000);const p=Object.assign({},INIT,ov);for(const k in p)e.set(k,p[k]);for(const k of e.smoothKeys)e.S[k]=e.P[k];
 const notes=demo==='chords'?[57,60,64,69]:demo==='pluck'?[57,60,64]:demo==='bass'?[33]:[69];
 const L=new Float32Array(128),R=new Float32Array(128);let pk=0;
 for(let rep=0;rep<3;rep++){notes.forEach(n=>e.keyOn(n,0.85));for(let b=0;b<375*2;b++){e.render(L,R,128);for(let i=0;i<128;i++)pk=Math.max(pk,Math.abs(L[i]),Math.abs(R[i]));}notes.forEach(n=>e.keyOff(n));for(let b=0;b<200;b++)e.render(L,R,128);}
 const db=20*Math.log10(pk);const trim=+(-6-db).toFixed(1);
 out.push([name,db.toFixed(1),trim]);}
console.log(JSON.stringify(out));
