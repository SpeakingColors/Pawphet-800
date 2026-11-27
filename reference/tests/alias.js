const {PawEngine}=require('../engine.js');
function fft(re,im){const n=re.length;for(let i=1,j=0;i<n;i++){let b=n>>1;for(;j&b;b>>=1)j^=b;j^=b;if(i<j){[re[i],re[j]]=[re[j],re[i]];[im[i],im[j]]=[im[j],im[i]];}}
 for(let len=2;len<=n;len<<=1){const a=-2*Math.PI/len;for(let i=0;i<n;i+=len)for(let j=0;j<len/2;j++){const c=Math.cos(a*j),s=Math.sin(a*j);const ur=re[i+j],ui=im[i+j];const vr=re[i+j+len/2]*c-im[i+j+len/2]*s,vi=re[i+j+len/2]*s+im[i+j+len/2]*c;re[i+j]=ur+vr;im[i+j]=ui+vi;re[i+j+len/2]=ur-vr;im[i+j+len/2]=ui-vi;}}}
function test(os,note,wave,extra){const sr=48000,e=new PawEngine(sr);e.set('os',os);
 const base={bFine:0,drift:0,cutoff:1,res:0,envAmt:0,kbd:0,mixB:0,mixA:1,aSaw:0,aTri:0,aPulse:0,fA:0,fS:1,aA:0,aS:1,lfoAmt:0,volume:0.7};
 for(const k in base)e.set(k,base[k]);e.set(wave,1);if(extra)for(const k in extra)e.set(k,extra[k]);
 for(const k of e.smoothKeys)e.S[k]=e.P[k];
 e.keyOn(note,1);const N=65536,L=new Float32Array(128),R=new Float32Array(128);const x=[];
 for(let b=0;b<(N+48000)/128;b++){e.render(L,R,128);for(let i=0;i<128;i++)x.push(L[i]);}
 const re=new Float64Array(N),im=new Float64Array(N);for(let i=0;i<N;i++){const w=0.5-0.5*Math.cos(2*Math.PI*i/N);re[i]=x[48000+i]*w;}
 fft(re,im);const f0=440*Math.pow(2,(note-69)/12);let tot=0,al=0;
 for(let k=1;k<N/2;k++){const p=re[k]**2+im[k]**2;const f=k*sr/N;tot+=p;const h=f/f0;const d=Math.abs(h-Math.round(h))*f0;if(d>f0*0.03+6)al+=p;}
 return (10*Math.log10(al/tot)).toFixed(1);}
for(const [name,note,w,ex] of [['saw C7 2093Hz',96,'aSaw'],['pulse 30% 2093Hz',96,'aPulse',{aPW:0.3}],['saw 4186Hz',108,'aSaw'],['tri 2093Hz',96,'aTri'],['sync sweep saw',84,'aSaw',{sync:1,aFreq:19}]])
 console.log(name.padEnd(18),'alias dB  2x:',test(2,note,w,ex),' 4x:',test(4,note,w,ex));
for(const note of [48,60,72]) console.log(('sync note '+note).padEnd(18),'alias dB  2x:',test(2,note,'aSaw',{sync:1,aFreq:19}),' 4x:',test(4,note,'aSaw',{sync:1,aFreq:19}));
