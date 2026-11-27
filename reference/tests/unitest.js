const {PawEngine}=require('../engine.js');const {INIT,FACTORY}=require('../presets.js');
function r(ut,notes){const e=new PawEngine(48000);const p=Object.assign({},INIT,FACTORY[0][3]);for(const k in p)e.set(k,p[k]);e.set('vmode',ut);for(const k of e.smoothKeys)e.S[k]=e.P[k];
 notes.forEach(n=>e.keyOn(n,0.85));const L=new Float32Array(128),R=new Float32Array(128);let s=0,c=0,act=0;
 for(let b=0;b<375*3;b++){e.render(L,R,128);if(b>375)for(let i=0;i<128;i++){s+=L[i]*L[i]+R[i]*R[i];c+=2;}}act=e.voices.filter(v=>v.on).length;return [(10*Math.log10(s/c)).toFixed(1)+' dB',act+' voices'];}
console.log('poly chord   ',r(0,[57,60,64,69]));console.log('unison chord ',r(1,[57,60,64,69]));console.log('poly 1 note  ',r(0,[57]));console.log('unison 1 note',r(1,[57]));
