# Makes the Clean Vender's front out of the user's photograph: knobs without a painted mark, BRIGHT with its light on and off.
#   sips -s format png vender-from-user.webp --out <folder>/src.png
#   python3 vender.py <folder> && swiftc page-to-files.swift -o <folder>/run && <folder>/run file://<folder>/make.html <folder>
# off.png -> Assets/amp7.jpg, on.png -> amp7bright.jpg. Where the knobs are: stage::knobOnPhoto in Source/gui/Stage.h
import base64, sys
S=sys.argv[1]+'/'
b=base64.b64encode(open(S+'src.png','rb').read()).decode()
open(S+'make.html','w').write('''<canvas id=c></canvas><script>
const img=new Image(); img.onerror=()=>{window.err='image'}; img.onload=()=>{ try { go(); } catch(e) { window.err=''+e+e.stack; } }; img.src='data:image/png;base64,'''+b+'''';
function go(){
 const W=1774,H=887,make=()=>{const c=document.createElement('canvas');c.width=W;c.height=H;const g=c.getContext('2d',{willReadFrequently:true});g.drawImage(img,0,0);marks(g);return [c,g];};
 // The painted marks go: the black ring is continued with its own ribs from both sides, the cap is smoothed across
 function marks(g){ for(const m of [361.2,610.2,750.4,893.8,1033.6,1193.6,1351.8]){ const R=50,l=Math.round(m)-R,t=624-R,n=2*R+1,D=g.getImageData(l,t,n,n),p=D.data,o=new Uint8ClampedArray(p),cx=m-l,cy=R;
   const at=(x,y,k)=>{ const i=Math.floor(x),j=Math.floor(y),u=x-i,v=y-j,q=(a,b)=>o[4*(b*n+a)+k]; return (q(i,j)*(1-u)+q(i+1,j)*u)*(1-v)+(q(i,j+1)*(1-u)+q(i+1,j+1)*u)*v; };
   for(let y=0;y<R-6;y++)for(let x=R-14;x<=R+14;x++){ const dx=x-cx,dy=y-cy,r=Math.hypot(dx,dy); if(r>46||r<7)continue;
     const cap=r<=31.5,wide=cap?7:5.6, off=dx-0.8, edge=Math.max(0,Math.min(1,(wide+1.5-Math.abs(off))/1.5)); if(edge<=0)continue;
     const a=Math.atan2(dy,dx),w=Math.max(0,Math.min(1,.5+off/(2*wide)));
     for(let k=0;k<3;k++){ const i=4*(y*n+x)+k, ring=(q)=>at(cx+r*Math.cos(a+q),cy+r*Math.sin(a+q),k), side=(q)=>(at(cx+.8+q*(wide+1),y,k)+at(cx+.8+q*(wide+2.5),y,k))/2;
       p[i]=o[i]*(1-edge)+edge*(cap?side(-1)*(1-w)+side(1)*w:ring(-.21)*(1-w)+ring(.21)*w); } }
   g.putImageData(D,l,t); } }
 function light(g,on){ const x=469.7,y=635.2; if(on){ g.globalCompositeOperation='lighter'; const h=g.createRadialGradient(x,y,2,x,y,22); h.addColorStop(0,'rgba(255,244,222,.55)');h.addColorStop(.35,'rgba(255,236,205,.20)');h.addColorStop(1,'rgba(255,236,205,0)'); g.fillStyle=h; g.fillRect(x-24,y-24,48,48); g.globalCompositeOperation='source-over'; }
   else { g.save(); g.beginPath(); g.arc(x,y,8.6,0,7); g.clip(); g.fillStyle='#1b1b1c'; g.fillRect(x-10,y-10,20,20); g.restore(); const h=g.createRadialGradient(x-1.2,y-1.4,.5,x,y,6); h.addColorStop(0,'#77726b');h.addColorStop(.8,'#48443f');h.addColorStop(1,'#2a2826'); g.fillStyle=h; g.beginPath(); g.arc(x,y,5.8,0,7); g.fill(); } }
 // Fills the whole picture: a little of the room goes left and right
 const full=(c)=>{ const o=document.createElement('canvas'); o.width=1800;o.height=925; const h=o.getContext('2d'); h.imageSmoothingQuality='high'; const s=925/H;
   h.setTransform(s,0,0,s,(1800-W*s)/2,0); h.drawImage(c,0,0); return o.toDataURL('image/png'); };
 const [a,ga]=make(); light(ga,false);
 const [c,gc]=make(); light(gc,true);
 window.result=JSON.stringify({'off.png':full(a),'on.png':full(c)});
}</script>''')
