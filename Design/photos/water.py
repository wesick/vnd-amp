# Makes Black Waters' stream: a loop of 48 pictures of the foot of amp12.jpg, one under the other (4 s at 12 a second).
#   python3 water.py ../../Assets/amp12.jpg <folder> && swiftc page-to-files.swift -o <folder>/run && <folder>/run file://<folder>/water.html <folder>
# loop.png -> Assets/water12.jpg. Drawn by stage::Stage in Source/gui/Stage.h
import base64, sys
b=base64.b64encode(open(sys.argv[1],'rb').read()).decode()
open(sys.argv[2]+'/water.html','w').write('''<canvas id=c></canvas><script>
const img=new Image(); img.onerror=()=>{window.err='image'}; img.onload=()=>{ try { go(); } catch(e) { window.err=''+e+e.stack; } }; img.src='data:image/jpeg;base64,'''+b+'''';
function go(){
 const W=1800,Y=800,H=125,N=48,T=2*Math.PI;
 const c=document.createElement('canvas');c.width=W;c.height=H;const g=c.getContext('2d',{willReadFrequently:true});g.drawImage(img,0,Y,W,H,0,0,W,H);
 const src=g.getImageData(0,0,W,H).data;
 const out=document.createElement('canvas');out.width=W;out.height=H*N;const og=out.getContext('2d');
 const ramp=(v,a,b)=>{const t=Math.max(0,Math.min(1,(v-a)/(b-a)));return t*t*(3-2*t);};
 for(let f=0;f<N;f++){ const D=g.createImageData(W,H),p=D.data,t=f/N;
  for(let y=0;y<H;y++)for(let x=0;x<W;x++){ const i=4*(y*W+x);
   const w=ramp(y,5,24)*ramp(x,240,400)*(1-ramp(x,1470,1610)), near=.55+.6*y/H;
   let sx=x,sy=y,light=1,mist=0;
   if(w>0){
    // Ripples that travel to the right, each a whole number of times in a loop so that it never jumps
    const a=Math.sin(T*(x/150+y/34-2*t)), b=Math.sin(T*(x/67-y/21-3*t)+1.7), e=Math.sin(T*(x/240+y/13-t*4)+4);
    sx=x-w*near*(5.5*a+3*b+1.5*e); sy=y-w*near*(2.2*Math.sin(T*(x/96+y/27-2*t)+.6)+1.1*b);
    sx=Math.max(0,Math.min(W-1.001,sx)); sy=Math.max(0,Math.min(H-1.001,sy)); }
   const x0=sx|0,y0=sy|0,fx=sx-x0,fy=sy-y0,j=4*(y0*W+x0),k=j+4*(x0<W-1?1:0),l=4*W*(y0<H-1?1:0);
   const px=[0,1,2].map(n=>(src[j+n]*(1-fx)+src[k+n]*fx)*(1-fy)+(src[j+l+n]*(1-fx)+src[k+l+n]*fx)*fy);
   if(w>0){
    const glint=Math.sin(T*(x/80+y/9-4*t))*Math.sin(T*(x/240-y/23-t)+2);
    const gold=Math.max(0,Math.min(1,(Math.min(px[0],px[1])-px[2]-8)/60));
    light=1+w*(.55*gold*glint+.12*glint);
    // Thin streaks of light running with the current
    const s=Math.sin(T*(x/240-t)+y*.9)+Math.sin(T*(x/120-2*t)+y*.37+2)+Math.sin(T*(x/80-3*t)-y*.61);
    mist=w*(Math.pow(Math.max(0,s/3),3)*26*near
        +14*Math.pow(.5+.5*Math.sin(T*(x/600-t)+y/19),2)*Math.sin(Math.PI*y/H)*(.6+.4*Math.sin(T*(x/360-t)+3))); }
   p[i]=Math.min(255,px[0]*light+mist*1.05); p[i+1]=Math.min(255,px[1]*light+mist); p[i+2]=Math.min(255,px[2]*light+mist*.85); p[i+3]=255; }
  og.putImageData(D,0,f*H); }
 window.result=JSON.stringify({'loop.png':out.toDataURL('image/png')});
}</script>''')
