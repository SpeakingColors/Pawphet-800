const {PawEngine}=require('../engine.js');const {INIT}=require('../presets.js');
function run(aA,mods,note,sec){const e=new PawEngine(48000);const p=Object.assign({},INIT,{aSaw:1,bSaw:1,mixA:0.7,mixB:0.7,cutoff:0.9,res:0.1,envAmt:0,aS:1,aD:0.5,aR:0.3,aA,fA:0,fS:1,fD:0.5},mods||{});for(const k in p)e.set(k,p[k]);e.set('poly',32);for(const k of e.smoothKeys)e.S[k]=e.P[k];
 const out=[];const L=new Float32Array(128),R=new Float32Array(128);
 e.keyOn(note||57,0.9);for(let b=0;b<Math.ceil((sec||0.3)*375);b++){e.render(L,R,128);for(let i=0;i<128;i++)out.push(L[i]);}
 // metrics: first-difference high-passed energy in first 8 ms vs steady (200-250 ms)
 const d=(a,b)=>{let m=0,s=0;for(let i=a;i<b;i++){const x=out[i]-out[i-1];m=Math.max(m,Math.abs(x));s+=x*x;}return {max:m,rms:Math.sqrt(s/(b-a))};};
 const on=d(1,384),st=d(9600,12000);
 const pk=Math.max(...out.slice(9600,12000).map(Math.abs));
 return {firstMs_maxStep:+on.max.toFixed(4),steadyMaxStep:+st.max.toFixed(4),ratio:+(on.max/st.max).toFixed(2),hfRatio:+(on.rms/st.rms).toFixed(2),peak:+pk.toFixed(3)};}
module.exports={run};
if(require.main===module){
 for(const a of [0,0.05,0.15,0.3])console.log('aA',a,JSON.stringify(run(a)));
 console.log('stack 4x aA0',JSON.stringify(run(0,{vmode:4,uniVoices:4,layers:3})));
 console.log('pulse aA0',JSON.stringify(run(0,{aSaw:0,bSaw:0,aPulse:1,bPulse:1})));
 console.log('bass aA0 note33',JSON.stringify(run(0,{},33)));
}
// second-difference (HF) energy per ms in the first 6 ms vs steady
if(require.main===module){
 const {PawEngine}=require('../engine.js');
 function hf(aA,mods){const e=new PawEngine(48000);const p=Object.assign({},INIT,{aSaw:1,bSaw:1,mixA:0.7,mixB:0.7,cutoff:0.9,res:0.1,envAmt:0,aS:1,aD:0.5,aR:0.3,aA,fA:0,fS:1,fD:0.5},mods||{});for(const k in p)e.set(k,p[k]);e.set('poly',32);for(const k of e.smoothKeys)e.S[k]=e.P[k];
  const out=[];const L=new Float32Array(128),R=new Float32Array(128);e.keyOn(57,0.9);for(let b=0;b<40;b++){e.render(L,R,128);for(let i=0;i<128;i++)out.push(L[i]);}
  const hp=i=>out[i]-2*out[i-1]+out[i-2];const w=(a,b)=>{let s=0;for(let i=a;i<b;i++)s+=hp(i)**2;return Math.sqrt(s/(b-a));};
  const st=w(3000,4800);return [0,1,2,3,4,5].map(m=>(w(2+m*48,2+(m+1)*48)/st).toFixed(2)).join(' ');}
 console.log('HF per ms (1.0 = steady) aA0:',hf(0)); console.log('HF per ms aA0 stack4:',hf(0,{vmode:4,uniVoices:4,layers:3}));
}
