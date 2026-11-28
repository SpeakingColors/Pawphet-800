const {PawEngine}=require('../engine.js');const {INIT,FACTORY}=require('../presets.js');
const e=new PawEngine(48000);const p=Object.assign({},INIT,FACTORY[0][3]);for(const k in p)e.set(k,p[k]);e.set('vmode',4);e.set('uniVoices',4);for(const k of e.smoothKeys)e.S[k]=e.P[k];
[57,60,64,69].forEach(n=>e.keyOn(n,.85));const L=new Float32Array(128),R=new Float32Array(128);let prev=0,mx=[0,0,0];
function blk(tag,B){let m=0;for(let b=0;b<B;b++){e.render(L,R,128);for(let i=0;i<128;i++){m=Math.max(m,Math.abs(L[i]-prev));prev=L[i];}}return m;}
blk('warm',400);const before=blk('before',200);e.set('layers',4);const during=blk('during',40);const after=blk('after',200);e.set('layerOct',1);const oct=blk('oct',40);e.set('layers',1);const off=blk('off',40);
console.log({before,during,after,oct,off});
