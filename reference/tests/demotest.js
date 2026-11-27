const {PawEngine}=require('../engine.js');const {INIT,FACTORY}=require('../presets.js');
const fs=require('fs');const DEMOS=JSON.parse(fs.readFileSync(require('path').join(__dirname,'../demos.js'),'utf8').replace('const DEMOS=','').trim().replace(/;$/,''));
let bad=0,n=0;
for(const [name,cat,dk,ov,genre] of FACTORY){
  const list=DEMOS[dk]||DEMOS.chords;let idx=genre?list.findIndex(d=>d.g===genre):0;if(idx<0)idx=0;
  for(const d of [list[idx]]){
    const e=new PawEngine(48000);const p=Object.assign({},INIT,ov);for(const k in p)e.set(k,p[k]);e.set('poly',32);e.set('bpm',d.bpm);for(const k of e.smoothKeys)e.S[k]=e.P[k];
    e.demo={ev:d.ev.slice().sort((a,b)=>a[0]-b[0]),len:d.len};e.demoT=0;e.demoIdx=0;e.demoOn=[];
    const L=new Float32Array(128),R=new Float32Array(128);const secs=60/d.bpm*d.len*2;let pk=0,nan=0;
    for(let b=0;b<secs*375;b++){e.render(L,R,128);for(let i=0;i<128;i++){const x=Math.max(Math.abs(L[i]),Math.abs(R[i]));if(!isFinite(x))nan++;pk=Math.max(pk,x);}}
    const stuck=e.voices.filter(v=>v.on&&v.gate).length;
    const pdb=20*Math.log10(pk+1e-9);n++;
    if(nan||pdb>-0.5||pdb<-30){bad++;console.log('CHECK',name,'|',dk,d.name,'peak',pdb.toFixed(1),'nan',nan);}
  }}
console.log('tested',n,'preset+demo pairs; flagged',bad);
