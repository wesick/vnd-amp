# The bass amps' fronts (13 violet, 14 clinic, 15 orange: o.png from citrus-bass-from-user.webp,
# 16 black metal: g.png from grave-bass-from-user.webp)
# The bass amps' fronts out of the user's photographs: knobs without a painted mark, every light off (amp13/14.jpg),
# the same with every light on (amp13lit/14lit.jpg), and the small pictures for the list.
#   sips -s format png violet-bass-from-user.webp --out <folder>/v.png ; the same for clinic-bass-from-user.webp -> c.png
#   python3 bass.py <folder> && swiftc page-to-files.swift -o <folder>/run && <folder>/run file://<folder>/make.html <folder>
# Where the knobs and keys are: stage::knobOnPhoto and stage::bassKeys in Source/gui/Stage.h
import base64, sys
S = sys.argv[1] + '/'
data = lambda n: 'data:image/png;base64,' + base64.b64encode(open(S + n, 'rb').read()).decode()
open(S + 'make.html', 'w').write('<script>const V="' + data('v.png') + '",C="' + data('c.png') + '",O="' + data('o.png') + '",G="' + data('g.png') + '";' + r'''
const W=1748,H=900;
const load=src=>new Promise((ok,no)=>{const i=new Image();i.onload=()=>ok(i);i.onerror=no;i.src=src;});
function canvas(w,h){const c=document.createElement('canvas');c.width=w;c.height=h;return [c,c.getContext('2d',{willReadFrequently:true})];}
// The pointer is the brightest column above the middle of a knob
function middle(g,x,y){const d=g.getImageData(x-9,y-30,19,18).data;let best=9,most=-1;
  for(let i=0;i<19;i++){let s=0;for(let j=0;j<18;j++){const k=4*(j*19+i);s+=d[k]+d[k+1]+d[k+2];}if(s>most){most=s;best=i;}}return x-9+best;}
// What stands straight up from the middle is filled from the same ring a little to the left and right
function unmark(g,cx,cy,r0,r1,half,th=Math.PI/2){const R=r1+4,D=g.getImageData(cx-R,cy-R,2*R+1,2*R+1),p=D.data,o=new Uint8ClampedArray(p),n=2*R+1;
  const at=(x,y,k)=>{const x0=Math.floor(x),y0=Math.floor(y),fx=x-x0,fy=y-y0,q=(a,b)=>o[4*(b*n+a)+k];
    return (q(x0,y0)*(1-fx)+q(x0+1,y0)*fx)*(1-fy)+(q(x0,y0+1)*(1-fx)+q(x0+1,y0+1)*fx)*fy;};
  for(let y=0;y<R;y++)for(let x=0;x<n;x++){const dx=x-R,dy=y-R,r=Math.hypot(dx,dy);const a=Math.atan2(-dy,dx),across=Math.abs(r*Math.sin(a-th));if(r<r0||r>r1||across>half+2||Math.cos(a-th)<=0)continue;
    const turn=(half+5)/Math.max(r,half+5),edge=Math.min(1,(half+2-across)/3,(r-r0)/3+.3,(r1-r)/3+.3);
    for(let k=0;k<3;k++){const v=(at(R+r*Math.cos(a+turn),R-r*Math.sin(a+turn),k)+at(R+r*Math.cos(a-turn),R-r*Math.sin(a-turn),k))/2;
      const i=4*(y*n+x)+k;p[i]=o[i]*(1-edge)+v*edge;}}
  g.putImageData(D,cx-R,cy-R);}
// The lit ring on the left of a knob is taken from the unlit one on the right
function unring(g,cx,cy,r0,r1){const R=r1+1,D=g.getImageData(cx-R,cy-R,2*R+1,2*R+1),p=D.data,o=new Uint8ClampedArray(p),n=2*R+1;
  for(let y=0;y<n;y++)for(let x=0;x<=R;x++){const r=Math.hypot(x-R,y-R);if(r<r0||r>r1||y-R>.72*r)continue;const edge=Math.min(1,(r-r0)/2+.3,(r1-r)/2+.3);
    for(let k=0;k<3;k++){const i=4*(y*n+x)+k;p[i]=o[i]*(1-edge)+o[4*(y*n+(n-1-x))+k]*edge;}}
  g.putImageData(D,cx-R,cy-R);}
function recolour(g,[x,y,w,h],f){const D=g.getImageData(x,y,w,h),p=D.data;
  for(let i=0;i<p.length;i+=4){const out=f(p[i],p[i+1],p[i+2]);p[i]=out[0];p[i+1]=out[1];p[i+2]=out[2];}g.putImageData(D,x,y);}
// A stretch of a panel made empty: every row runs from the colour of a clean column on the left to one on the right
let seed=7; const rnd=()=>(seed=(seed*16807)%2147483647)/2147483647;
function clear(g,x0,x1,y0,y1,left,right,fine){ const w=x1-x0,A=g.getImageData(left,y0,6,y1-y0).data,B=g.getImageData(right,y0,6,y1-y0).data,D=g.getImageData(x0,y0,w,y1-y0),p=D.data;
  for(let j=0;j<y1-y0;j++){ const L=[0,0,0],R=[0,0,0]; for(let i=0;i<6;i++)for(let k=0;k<3;k++){L[k]+=A[4*(j*6+i)+k]/6;R[k]+=B[4*(j*6+i)+k]/6;}
    let grain=0; for(let i=0;i<w;i++){ grain=grain*.82+(rnd()-.5)*fine; const t=i/(w-1); for(let q=0;q<3;q++)p[4*(j*w+i)+q]=L[q]*(1-t)+R[q]*t+grain; } }
  g.putImageData(D,x0,y0); }
// A knob with its scale, from one place on the photograph to another, matched to the metal it lands on
function move(g,from,fx,tx,cy,r){ const n=2*r+1,S=from.getImageData(fx-r,cy-r,n,n).data,D=g.getImageData(tx-r,cy-r,n,n),p=D.data;
  for(let y=0;y<n;y++){ const d=[0,0,0]; for(let x=0;x<5;x++)for(const e of [x,n-1-x])for(let k=0;k<3;k++)d[k]+=(p[4*(y*n+e)+k]-S[4*(y*n+e)+k])/10;
    for(let x=0;x<n;x++){ const q=Math.hypot(x-r,y-r); if(q>=r)continue; const edge=Math.min(1,(r-q)/5),far=Math.max(0,Math.min(1,(q-r+14)/10));
      for(let k=0;k<3;k++){ const i=4*(y*n+x)+k; p[i]=p[i]*(1-edge)+(S[i]+d[k]*far)*edge; } } }
  g.putImageData(D,tx-r,cy-r); }
function writer(g,colour){ return (t,x,y,size)=>{ g.fillStyle=colour; g.textAlign='center'; g.font='700 '+(size||16)+'px "Roboto Condensed","HelveticaNeue-CondensedBold","Arial Narrow",sans-serif'; g.fillText(t,x,y); }; }
function lamp(g,x,y,r,a,b){ const f=g.createRadialGradient(x-2,y-2,1,x,y,r); f.addColorStop(0,a); f.addColorStop(1,b); g.fillStyle=f; g.beginPath(); g.arc(x,y,r,0,7); g.fill(); }
const full=c=>{const [o,h]=canvas(1800,925);h.imageSmoothingQuality='high';const s=1800/W;h.setTransform(s,0,0,s,0,(925-H*s)/2);h.drawImage(c,0,0);return o.toDataURL('image/jpeg',.93);};
const thumb=(c,x,y,w,h)=>{const [o,g]=canvas(384,185);g.imageSmoothingQuality='high';g.drawImage(c,x,y,w,h,0,0,384,185);return o.toDataURL('image/jpeg',.9);};
(async()=>{ try {
 const out={}, found={};
 const copy=img=>{const [c,g]=canvas(W,H);g.drawImage(img,0,0);return [c,g];};
 const v=await load(V), k=await load(C), o=await load(O), m=await load(G);
 // The violet amp
 { const [c,g]=copy(v); const xs=[407,541,678,775,872,970,1067,1366].map(x=>middle(g,x,586)); found.violet=xs;
   unring(g,xs[0],586,33,49); unring(g,xs[1],586,33,49);
   xs.forEach(x=>unmark(g,x,586,0,48,6));
   const [lit,l]=copy(c); out['thumb13.jpg']=thumb(v,170,232,1420,684);
   // the same picture holds the red tube on the wall switched off, for the plugin to blink it
   { const x0=0,y0=0,w=600,h=300,D=l.getImageData(x0,y0,w,h),p=D.data;
     for(let y=0;y<h;y++)for(let x=0;x<w;x++){ const i=4*(y*w+x),r=p[i],gr=p[i+1],b=p[i+2];
       const t=Math.max(0,Math.min(1,((x-225)*165+(y-35)*88)/(165*165+88*88))),d=Math.hypot(x-225-165*t,y-35-88*t);
       const near=Math.exp(-d*d/(130*130)), red=Math.max(0,Math.min(1,(r-b*.9-25)/90)), edge=Math.min(1,(w-x)/80,(h-y)/60);
       let f=.8*near*edge; if(d<30) f=Math.max(f,Math.min(1,(30-d)/10)*.9);
       const dim=[r*.22+10,gr*.45+6,b*.55+12], k=f*Math.max(red,d<24?1:0); for(let q=0;q<3;q++)p[i+q]=p[i+q]*(1-k)+dim[q]*k; }
     l.putImageData(D,x0,y0); }
   recolour(l,[1157,570,57,38],(r,gr,b)=>{const m=(r+gr+b)/3;return [m*.45,m*.8+8,Math.min(255,m*1.9+40)];});
   recolour(g,[1215,568,61,42],(r,gr,b)=>{const m=Math.max(gr,b)*.75+r*.12;return r>gr*1.6&&r>90?[m*.75+10,m*.5+6,m*.85+14]:[Math.min(r,m+30),gr,b];});
   recolour(g,[1448,536,52,78],(r,gr,b)=>r>gr*1.6&&r>70?[r*.3+8,gr*.5+4,b*.5+10]:[r,gr,b]);
   out['amp13.jpg']=full(c); out['amp13lit.jpg']=full(lit); }
 // The clinic amp: the photograph's panel laid out again with the controls of the 1972 factory drawing
 { const [c,g]=copy(k); const xs=[434,608,701,798,896,991,1093,1183,1343].map(x=>middle(g,x,576)); found.clinic=xs;
   xs.forEach(x=>unmark(g,x,576,4,40,6));
   const [clean,cg]=copy(c);
   clear(g,557,1299,498,650,549,549,5);
   clear(g,492,550,512,536,484,552,4); clear(g,494,546,579,601,486,548,4); clear(g,330,378,536,560,322,380,4); clear(g,328,380,600,622,320,382,4);
   for(const [from,to] of [[xs[1],680],[xs[2],820],[xs[3],960],[xs[5],1100]]) move(g,cg,from,to,576,46);
   const text=writer(g,'#14161a');
   text('BASS',680,520); text('MIDRANGE',820,520); text('MID FREQ',960,520); text('TREBLE',1100,520);
   for(const x of [680,820,1100]){ text('0',x-19,633); text('10',x+19,633); }
   text('220 Hz',917,629,13); text('800',960,638,13); text('3 kHz',1002,629,13);
   text('ULTRA HI',522,532,14); text('ULTRA LO',522,596,14); text('BASS CUT',353,555,14);
   g.fillStyle='#2b5fae'; g.fillRect(569,500,2,146); g.fillRect(1222,500,2,146);
   const [lit,l]=copy(c); out['thumb14.jpg']=thumb(c,170,232,1420,684);
   const dark=(r,gr,b)=>b>r*1.25&&b>80?[(r+gr)*.16+14,(r+gr)*.17+17,(r+gr)*.2+24]:[r,gr,b];
   for(const box of [[500,539,44,30],[500,602,44,30]]) recolour(g,box,dark);
   lamp(g,1416,573,14,'#5b6673','#1b2029');
   recolour(l,[340,570,25,22],(r,gr,b)=>[r*.5+10,gr*.7+70,Math.min(255,b+150)]);
   out['amp14.jpg']=full(c); out['amp14lit.jpg']=full(lit); }
 // The orange amp: only Gain, Bass, Middle, Treble and Master
 { const [c,g]=copy(o); const xs=[413,620,728,837,944,1048,1175,1350].map(x=>middle(g,x,566)); found.orange=xs;
   xs.forEach(x=>unmark(g,x,566,0,41,5));
   const [clean,cg]=copy(c);
   clear(g,470,1297,494,646,463,463,3);
   clear(g,303,366,522,625,295,295,3);
   for(const [from,to] of [[xs[1],660],[xs[2],840],[xs[5],1020]]) move(g,cg,from,to,566,44);
   const text=writer(g,'#f1e7da');
   text('BASS',660,512,17); text('MIDDLE',840,512,17); text('TREBLE',1020,512,17);
   for(const x of [660,840,1020]){ text('0',x-28,631,14); text('10',x+28,631,14); }
   g.fillStyle='#d8cdc0'; g.fillRect(539,500,2,140); g.fillRect(1180,500,2,140);
   const [lit,l]=copy(c); out['thumb15.jpg']=thumb(c,120,180,1520,732);
   lamp(g,1440,554,15,'#7a4320','#2a1608');
   out['amp15.jpg']=full(c); out['amp15lit.jpg']=full(lit); }
 // The black metal amp: its pointers stand 25 degrees to the right of straight up
 { const [c,g]=copy(m); for(const cx of [509,697,836,972,1150,1303]){ const cy=595,R=42,n=2*R+1,D=g.getImageData(cx-R,cy-R,n,n),p=D.data,o=new Uint8ClampedArray(p);
     for(let y=0;y<n;y++)for(let x=0;x<n;x++){ const dx=x-R,dy=R-y,r=Math.hypot(dx,dy),a=Math.atan2(dy,dx)*180/Math.PI; if(r>40||a<28||a>90)continue;
       const edge=Math.min(1,(a-28)/8,(90-a)/4,(40-r)/3); for(let k=0;k<3;k++){const i=4*(y*n+x)+k; p[i]=o[i]*(1-edge)+o[4*(y*n+n-1-x)+k]*edge;} }
     g.putImageData(D,cx-R,cy-R); unmark(g,cx,cy,0,38,7);
     recolour(g,[cx-18,cy-38,37,40],(r,gr,b)=>r>gr*1.15?[gr+(r-gr)*.12,gr,b]:[r,gr,b]); }
   const [lit,l]=copy(c); out['thumb16.jpg']=thumb(m,100,230,1548,746);
   recolour(g,[366,586,34,23],(r,gr,b)=>r>60&&r>gr*1.7?[r*.22+6,gr*.5+3,b*.5+4]:[r,gr,b]);
   lamp(g,1420,579,13,'#5a1416','#1d0708');
   out['amp16.jpg']=full(c); out['amp16lit.jpg']=full(lit); }
 out['found.json']='data:,'+btoa(JSON.stringify(found));
 window.result=JSON.stringify(out);
 } catch(e) { window.err=''+e+e.stack; } })();
</script>''')
