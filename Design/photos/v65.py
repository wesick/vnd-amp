# Makes the V65's front out of the user's photograph: both channel lights, and tubes that can be cold or hot.
#   sips -s format png v65-from-user.webp --out <folder>/src.png
#   python3 v65.py <folder> && swiftc page-to-files.swift -o <folder>/run && <folder>/run file://<folder>/make.html <folder>
# lead.png -> Assets/amp11.jpg, rhythm.png -> amp11rhythm.jpg, hot.png -> amp11hot.jpg. Where things are: Source/gui/Stage.h
import base64, sys
S=sys.argv[1]+'/'
b=base64.b64encode(open(S+'src.png','rb').read()).decode()
open(S+'make.html','w').write('''<canvas id=c></canvas><script>
const img=new Image(); img.onerror=()=>{window.err='image'}; img.onload=()=>{ try { go(); } catch(e) { window.err=''+e+e.stack; } }; img.src='data:image/png;base64,'''+b+'''';
function go(){
 const W=1748,H=900,make=()=>{const c=document.createElement('canvas');c.width=W;c.height=H;const g=c.getContext('2d',{willReadFrequently:true});g.drawImage(img,0,0);return [c,g];};
 // One key with a soft edge, taken from (sy) and put at (dy), optionally with its green light turned red
 const X=310.5,R=607,L=652.5,half=21;
 function key(g,sy,dy,red){ const c=document.createElement('canvas'),n=2*half; c.width=n;c.height=n; const k=c.getContext('2d',{willReadFrequently:true}); k.drawImage(img,X-half,sy-half,n,n,0,0,n,n);
   const D=k.getImageData(0,0,n,n),p=D.data;
   for(let y=0;y<n;y++)for(let x=0;x<n;x++){ const i=4*(y*n+x);
     if(red){ const r=p[i],gr=p[i+1],bl=p[i+2],green=Math.max(0,Math.min(1,(gr-Math.max(bl,r*.75))/60)); const pale=Math.max(0,Math.min(1,(r-120)/110));
       p[i]=r*(1-green)+green*gr*1.12; p[i+1]=gr*(1-green)+green*(bl*.35+gr*(.06+.42*pale*pale)); p[i+2]=bl*(1-green)+green*(bl*.35+gr*.05); }
     const e=Math.min(x+.5,y+.5,n-x-.5,n-y-.5); p[i+3]=255*Math.max(0,Math.min(1,e/3)); }
   k.putImageData(D,0,0); g.drawImage(c,X-half,dy-half); }
 // The tubes: only what is orange changes. how < 1 cools them down, > 1 heats them up
 function tubes(g,how){ const x0=540,x1=1220,y0=290,y1=526,D=g.getImageData(x0,y0,x1-x0,y1-y0),p=D.data;
   for(let i=0;i<p.length;i+=4){ const r=p[i],gr=p[i+1],bl=p[i+2],o=Math.max(0,Math.min(1,(r-bl-10)/50)); if(!o)continue;
     const f=1+(how-1)*o; p[i]=Math.min(255,r*f); p[i+1]=Math.min(255,gr*(how<1?f*(1-.12*o):f)); p[i+2]=Math.min(255,bl*f); }
   g.putImageData(D,x0,y0); }
 const full=(c)=>{ const o=document.createElement('canvas'); o.width=1800;o.height=925; const h=o.getContext('2d'); h.imageSmoothingQuality='high'; const s=1800/W;
   h.fillStyle='#000'; h.fillRect(0,0,1800,925); h.setTransform(s,0,0,s,0,(925-H*s)/2); h.drawImage(c,0,0); return o.toDataURL('image/png'); };
 const [a,ga]=make(); key(ga,L,R,false); key(ga,R,L,true); tubes(ga,.5);
 const [b,gb]=make(); tubes(gb,.5);
 const [c,gc]=make(); tubes(gc,1.22);
 window.result=JSON.stringify({'lead.png':full(a),'rhythm.png':full(b),'hot.png':full(c)});
}</script>''')
