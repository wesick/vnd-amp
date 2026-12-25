# Makes Black Waters' front out of the user's photograph: knobs without a painted mark, a glow that can be low or high.
#   sips -s format png blackwaters-from-user.webp --out <folder>/src.png
#   python3 blackwaters.py <folder> && swiftc page-to-files.swift -o <folder>/run && <folder>/run file://<folder>/make.html <folder>
# cool.png -> Assets/amp12.jpg, hot.png -> amp12hot.jpg. Where the knobs are: stage::knobOnPhoto in Source/gui/Stage.h
import base64, sys
S=sys.argv[1]+'/'
b=base64.b64encode(open(S+'src.png','rb').read()).decode()
open(S+'make.html','w').write('''<canvas id=c></canvas><script>
const img=new Image(); img.onerror=()=>{window.err='image'}; img.onload=()=>{ try { go(); } catch(e) { window.err=''+e+e.stack; } }; img.src='data:image/png;base64,'''+b+'''';
function go(){
 const W=1748,H=900,make=()=>{const c=document.createElement('canvas');c.width=W;c.height=H;const g=c.getContext('2d',{willReadFrequently:true});g.drawImage(img,0,0);marks(g);return [c,g];};
 // The painted marks go, from side to side with what is left and right of them
 function marks(g){ for(const m of [386,524,660,796,932.5,1069,1204.5,1341]){ const n=17,y0=573,h=28;
   const probe=g.getImageData(Math.round(m)-8,580,17,12).data; let best=8,sum=0;
   for(let x=0;x<17;x++){let s=0;for(let y=0;y<12;y++)s+=probe[4*(y*17+x)]+probe[4*(y*17+x)+1]; if(s>sum){sum=s;best=x;}}
   const l=Math.round(m)-8+best-8,D=g.getImageData(l,y0,n,h),p=D.data,o=new Uint8ClampedArray(p);
   for(let y=0;y<h;y++)for(let x=2;x<n-2;x++)for(let k=0;k<3;k++){ const t=(x-2)/(n-5),i=4*(y*n+x)+k,a=4*y*n+k,z=4*(y*n+n-1)+k,edge=Math.min(1,(y+1)/3,(h-y)/3);
     p[i]=o[i]*(1-edge)+edge*((o[a]+o[a+4])/2*(1-t)+(o[z]+o[z-4])/2*t); }
   g.putImageData(D,l,y0); } }
 // The glow: only what is yellow behind the grille changes. how < 1 dims it, > 1 lights it up
 function glow(g,how){ const x0=200,x1=1550,y0=290,y1=515,D=g.getImageData(x0,y0,x1-x0,y1-y0),p=D.data;
   for(let i=0;i<p.length;i+=4){ const r=p[i],gr=p[i+1],bl=p[i+2],o=Math.max(0,Math.min(1,(Math.min(r,gr)-bl-6)/45)); if(!o)continue;
     const f=1+(how-1)*o; p[i]=Math.min(255,r*f); p[i+1]=Math.min(255,gr*f); p[i+2]=Math.min(255,bl*f); }
   g.putImageData(D,x0,y0); }
 const full=(c)=>{ const o=document.createElement('canvas'); o.width=1800;o.height=925; const h=o.getContext('2d'); h.imageSmoothingQuality='high'; const s=1800/W;
   h.setTransform(s,0,0,s,0,(925-H*s)/2); h.drawImage(c,0,0); return o.toDataURL('image/png'); };
 const [a,ga]=make(); glow(ga,.65);
 const [c,gc]=make(); glow(gc,1.3);
 window.result=JSON.stringify({'cool.png':full(a),'hot.png':full(c)});
}</script>''')
