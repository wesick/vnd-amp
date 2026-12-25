# Makes the Dark Magma's front out of the user's photograph: knobs without a painted mark, tubes that can be cold or hot.
#   sips -s format png magma-from-user.webp --out <folder>/src.png
#   python3 magma.py <folder> && swiftc page-to-files.swift -o <folder>/run && <folder>/run file://<folder>/make.html <folder>
# cool.png -> Assets/amp10.jpg, hot.png -> amp10hot.jpg. Where the knobs are: stage::knobOnPhoto in Source/gui/Stage.h
import base64, sys
S=sys.argv[1]+'/'
b=base64.b64encode(open(S+'src.png','rb').read()).decode()
open(S+'make.html','w').write('''<canvas id=c></canvas><script>
const img=new Image(); img.onerror=()=>{window.err='image'}; img.onload=()=>{ try { go(); } catch(e) { window.err=''+e+e.stack; } }; img.src='data:image/png;base64,'''+b+'''';
function go(){
 const W=1774,H=887,make=()=>{const c=document.createElement('canvas');c.width=W;c.height=H;const g=c.getContext('2d',{willReadFrequently:true});g.drawImage(img,0,0);marks(g);return [c,g];};
 // The painted marks go, from side to side with what is left and right of them
 function marks(g){ for(const m of [444.5,563,680.3,813.8,929.4,1045.3,1184.3,1305.7]){ const l=Math.round(m)-7,n=15,y0=620,h=38,D=g.getImageData(l,y0,n,h),p=D.data,o=new Uint8ClampedArray(p);
   for(let y=0;y<h;y++)for(let x=1;x<n-1;x++)for(let k=0;k<3;k++){ const t=x/(n-1),i=4*(y*n+x)+k,a=4*y*n+k,z=4*(y*n+n-1)+k,edge=Math.min(1,(y+1)/4,(h-y)/4);
     p[i]=o[i]*(1-edge)+edge*((o[a]+o[a+4])/2*(1-t)+(o[z]+o[z-4])/2*t); }
   g.putImageData(D,l,y0); } }
 // The tubes: only what is orange changes. how < 1 cools them down, > 1 heats them up
 function tubes(g,how){ const x0=560,x1=1240,y0=380,y1=558,D=g.getImageData(x0,y0,x1-x0,y1-y0),p=D.data;
   for(let i=0;i<p.length;i+=4){ const r=p[i],gr=p[i+1],bl=p[i+2],o=Math.max(0,Math.min(1,(r-bl-10)/50)); if(!o)continue;
     const f=1+(how-1)*o; p[i]=Math.min(255,r*f); p[i+1]=Math.min(255,gr*(how<1?f*(1-.12*o):f)); p[i+2]=Math.min(255,bl*f); }
   g.putImageData(D,x0,y0); }
 // Fills the whole picture: a little of the forest goes left and right
 const full=(c)=>{ const o=document.createElement('canvas'); o.width=1800;o.height=925; const h=o.getContext('2d'); h.imageSmoothingQuality='high'; const s=925/H;
   h.setTransform(s,0,0,s,(1800-W*s)/2,0); h.drawImage(c,0,0); return o.toDataURL('image/png'); };
 const [a,ga]=make(); tubes(ga,.5);
 const [c,gc]=make(); tubes(gc,1.22);
 window.result=JSON.stringify({'cool.png':full(a),'hot.png':full(c)});
}</script>''')
