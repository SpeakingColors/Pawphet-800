const {PawEngine}=require('./engine.js');const {INIT,FACTORY}=require('./presets.js');
function fft(re,im){const n=re.length;for(let i=1,j=0;i<n;i++){let b=n>>1;for(;j&b;b>>=1)j^=b;j^=b;if(i<j){[re[i],re[j]]=[re[j],re[i]];[im[i],im[j]]=[im[j],im[i]];}}
 for(let len=2;len<=n;len<<=1){const a=-2*Math.PI/len,wr=Math.cos(a),wi=Math.sin(a);for(let i=0;i<n;i+=len){let cr=1,ci=0;for(let k=0;k<len/2;k++){const ur=re[i+k],ui=im[i+k],vr=re[i+k+len/2]*cr-im[i+k+len/2]*ci,vi=re[i+k+len/2]*ci+im[i+k+len/2]*cr;re[i+k]=ur+vr;im[i+k]=ui+vi;re[i+k+len/2]=ur-vr;im[i+k+len/2]=ui-vi;const t=cr*wr-ci*wi;ci=cr*wi+ci*wr;cr=t;}}}}
function run(name,setup,note){const e=new PawEngine(48000);const p=Object.assign({},INIT);
 p.aSaw=1;p.bSaw=1;p.mixA=0.7;p.mixB=0.7;p.cutoff=0.85;p.res=0.1;p.envAmt=0;p.aS=1;p.fS=1;p.aA=0.02;p.aD=0.5;p.aR=0.5;
 for(const k in p)e.set(k,p[k]);e.set('poly',32);setup(e);for(const k of e.smoothKeys)e.S[k]=e.P[k];
 e.keyOn(note,0.85);const N=1<<17;const L=new Float32Array(N),R=new Float32Array(N);const bl=new Float32Array(128),br=new Float32Array(128);
 for(let b=0;b<200;b++)e.render(bl,br,128);let n=0;while(n<N){e.render(bl,br,128);for(let i=0;i<128&&n<N;i++,n++){L[n]=bl[i];R[n]=br[i];}}
 const re=new Float64Array(N),im=new Float64Array(N);for(let i=0;i<N;i++){const w=0.5-0.5*Math.cos(2*Math.PI*i/N);re[i]=L[i]*w;}fft(re,im);
 const f0=440*Math.pow(2,(note-69)/12),df=48000/N;const h=4,fc=f0*h;let sum=0,m1=0;const lo=Math.round((fc-0.45*f0)/df),hi=Math.round((fc+0.45*f0)/df);
 for(let k=lo;k<=hi;k++){const pw=re[k]*re[k]+im[k]*im[k];sum+=pw;m1+=pw*k*df;}const cen=m1/sum;let m2=0;for(let k=lo;k<=hi;k++){const pw=re[k]*re[k]+im[k]*im[k];m2+=pw*Math.pow(k*df-cen,2);}
 const bw=Math.sqrt(m2/sum);const cents=1200*Math.log2((cen+bw)/cen);
 let sl=0,sr=0,sx=0;for(let i=0;i<N;i++){sl+=L[i]*L[i];sr+=R[i]*R[i];sx+=L[i]*R[i];}
 console.log(name.padEnd(34),'rms',(10*Math.log10(sl/N)).toFixed(1),'dB','harm4 bw',bw.toFixed(2),'Hz (~',cents.toFixed(1),'ct )','L/R corr',(sx/Math.sqrt(sl*sr)).toFixed(2),'voices',e.voices.filter(v=>v.on).length);}
const n=57;
run('poly, layers 1',e=>{e.set('vmode',0);e.set('layers',1)},n);
run('poly, layers 4',e=>{e.set('vmode',0);e.set('layers',4)},n);
run('stack 4, layers 1',e=>{e.set('vmode',4);e.set('uniVoices',4);e.set('layers',1)},n);
run('stack 4, layers 3 (UI default)',e=>{e.set('vmode',4);e.set('uniVoices',4);e.set('layers',3)},n);
run('stack 8, layers 4',e=>{e.set('vmode',4);e.set('uniVoices',8);e.set('layers',4)},n);
run('stack 4 l3, detune .32 spread 0.7',e=>{e.set('vmode',4);e.set('uniVoices',4);e.set('layers',3);e.set('uniDetune',0.32);e.set('uniSpread',0.7)},n);
console.log('INIT defaults: uniDetune',INIT.uniDetune,'uniSpread',INIT.uniSpread,'uniVoices',INIT.uniVoices,'drift',INIT.drift);
