# Makes the Poor Kid's front out of the user's photograph: other letters, and knobs without a painted mark.
#   sips -s format png varshal-from-user.webp --out <folder>/src.png
#   python3 varshal.py <folder> && swiftc page-to-files.swift -o <folder>/run && <folder>/run file://<folder>/make.html <folder>
# Then varshal-clean.png as Assets/amp9.jpg. Where the knobs are: stage::knobOnPhoto in Source/gui/Stage.h
import base64, sys
S=sys.argv[1]+'/'
b=base64.b64encode(open(S+'src.png','rb').read()).decode()
open(S+'make.html','w').write('''<canvas id=c></canvas><script>
const img=new Image(); img.onerror=()=>{window.err='image'}; img.onload=()=>{ try { go(); } catch(e) { window.err=''+e+e.stack; } }; img.src='data:image/png;base64,'''+b+'''';
function go(){
 const W=1748,H=900,c=document.createElement('canvas'); c.width=W;c.height=H; const g=c.getContext('2d'); g.drawImage(img,0,0);
 const D=g.getImageData(0,0,W,H),p=D.data,o=new Uint8ClampedArray(p);
 const at=(x,y,k)=>o[4*(y*W+x)+k], put=(x,y,k,v)=>{p[4*(y*W+x)+k]=v;};
 const mean=(x,y0,y1,k,hw)=>{let s=0,n=0;for(let y=y0;y<=y1;y++)for(let i=-hw;i<=hw;i++){s+=at(x+i,y,k);n++;}return s/n;};
 // A label goes: light from the plate just above and below it, brushing from the clean strip above.
 function wipe(x0,y0,x1,y1,top,bot,sy){ const h=y1-y0;
  for(let x=x0;x<x1;x++) for(let k=0;k<3;k++){ const a=mean(x,top[0],top[1],k,5), b=mean(x,bot[0],bot[1],k,5), m=mean(x,sy[0],sy[1],k,5);
   for(let y=y0;y<y1;y++){ const t=(y-y0+.5)/h, n=sy[1]-sy[0], q=(y-y0)%(2*n), yy=sy[0]+(q<n?q:2*n-q); 
    const edge=Math.min(1,(x-x0+1)/6,(x1-x)/6,(y-y0+1)/3,(y1-y)/3);
    put(x,y,k,at(x,y,k)*(1-edge)+edge*(a*(1-t)+b*t+(at(x,yy,k)-m))); } } }
 for(const [a,b] of [[218,294],[344,411],[472,554],[615,682],[740,828],[878,960],[1010,1099],[1150,1228],[1276,1374],[1416,1505]]) wipe(a,624,b,649,[619,623],[649,652],[650,661]);
 wipe(214,484,306,512,[476,483],[513,520],[513,524]);
 // The painted white marks
 const K=[[372.5,371.5],[509.5,508],[647,645.7],[783,783],[921,921],[1058,1058],[1195,1195.5],[1332,1333]];
 for(const [f,m] of K){ const l=Math.round(m)-7,r=Math.round(m)+7; for(let y=533;y<564;y++) for(let x=l+1;x<r;x++) for(let k=0;k<3;k++){ const t=(x-l)/(r-l); 
   put(x,y,k,(at(l,y,k)+at(l-1,y,k))/2*(1-t)+(at(r,y,k)+at(r+1,y,k))/2*t); } }
 g.putImageData(D,0,0);
 // Full size, as every other amp picture
 const out=document.createElement('canvas'); out.width=1800; out.height=925; const h=out.getContext('2d'); h.imageSmoothingQuality='high'; const s=1800/W;
 h.setTransform(s,0,0,s,0,(925-900*s)/2); h.drawImage(c,0,0);
 const say=(t,x,y,px,sp,al)=>{ h.font='800 '+px+'px Avenir'; h.letterSpacing=sp+'px'; h.textAlign='left'; const w=h.measureText(t).width-sp; const X=al=='l'?x:x-w/2;
   h.fillStyle='rgba(255,226,160,.35)'; h.fillText(t,X+.3,y+.9); h.fillStyle='rgba(18,12,5,.97)'; h.fillText(t,X,y); };
 const L=['GAIN','TIGHT','BASS','MID','TREBLE','PRESENCE','DEPTH','MASTER'], X=[377,512.5,648,783,918.5,1054,1189.5,1325];
 L.forEach((t,i)=>say(t,X[i],643.3,19.6,1.15)); say('INPUT',256,643.3,19.6,1.15); say('POWER',1460,643.3,19.6,1.15); say('POOR KID',220,505.6,22.5,1.4,'l');
 const clean=out.toDataURL('image/png');
 h.lineCap='butt'; const V=[.62,.3,.5,.66,.52,.55,.45,.5]; K.forEach(([f],i)=>{ const a=(225-270*V[i])*Math.PI/180,ca=Math.cos(a),sa=-Math.sin(a),cy=566; h.strokeStyle='#e9e6de'; h.lineWidth=5.4; h.beginPath(); h.moveTo(f+ca*13,cy+sa*13); h.lineTo(f+ca*31,cy+sa*31); h.stroke(); });
 window.result=JSON.stringify({'varshal-clean.png':clean,'varshal-marks.png':out.toDataURL('image/png')});
}</script>''')
