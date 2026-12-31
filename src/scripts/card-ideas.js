// @ts-nocheck
// The figures of the ideas behind the cards. The first two cards have to be on the page.
import { audio, bring, playAt, withStrokes } from './strokes.js';
const $=s=>document.querySelector(s),$$=s=>[...document.querySelectorAll(s)];
const NS='http://www.w3.org/2000/svg';
function el(p,t,a={},txt){const e=document.createElementNS(NS,t);for(const k in a)e.setAttribute(k,a[k]);if(txt!=null)e.textContent=txt;p.append(e);return e}
const press=(all,on)=>all.forEach(b=>b.setAttribute('aria-pressed',b===on));
const AMB='#e5b96e',COR='#ee9f97',DIM='#a7a7a7',LINE='#3a3a3a',TXT='#f4f2ef';
// sound
const SP={harm:[1,2,3,4,5,6],saron:[1,2.34,2.76,4.75,5.08,5.91],gong:[1,1.013,1.48,2,2.021,2.67,3.02]};
// The curve is worked out from these, and they are what the recorded bodies are made of
const strike=(body,f,g=.09,sec=2.6,when=0)=>playAt(body==='harm'?'string':body,f,{when:audio().currentTime+.02+when,gain:4.1*g,lasts:sec});
// tabs
let playing=null;function stop(){clearTimeout(playing);playing=null;$('#idea-play').textContent='Play'}
// roughness, Plomp and Levelt as Sethares writes it
const rub=(f,g,a,b)=>{const s=.24/(.0207*Math.min(f,g)+18.96),d=Math.abs(f-g);return Math.min(a,b)*(Math.exp(-3.51*s*d)-Math.exp(-5.75*s*d))};
const rough=(sp,ct)=>{const r=2**(ct/1200),p=[1,r].flatMap(q=>SP[sp].map((k,i)=>[291*q*k,.88**i]));let t=0;p.forEach((a,i)=>p.slice(0,i).forEach(b=>t+=rub(a[0],b[0],a[1],b[1])));return t};
let spec='saron';
function curve(){const s=$('#idea-curve');s.replaceChildren();const X=c=>30+c/1250*940,Y=r=>350-r/1.3*320;
 for(const [c,n] of [[0,'same'],[702,'fifth'],[1200,'octave']]){el(s,'line',{x1:X(c),x2:X(c),y1:20,y2:350,stroke:LINE});el(s,'text',{x:X(c),y:385,'text-anchor':c?'middle':'start'},n)}
 for(const k of ['harm','saron']){let d='';for(let c=0;c<=1250;c+=5)d+=(c?'L':'M')+X(c).toFixed(1)+' '+Y(rough(k,c)).toFixed(1);el(s,'path',{d,fill:'none',stroke:k===spec?AMB:'#4a4a4a','stroke-width':k===spec?3:1.5})}
 el(s,'text',{x:44,y:36},'rough');el(s,'text',{x:44,y:340},'smooth');
 const g=+$('#idea-gap').value;el(s,'line',{x1:X(g),x2:X(g),y1:Y(rough(spec,g)),y2:350,stroke:AMB,'stroke-dasharray':'3 5'});el(s,'circle',{cx:X(g),cy:Y(rough(spec,g)),r:8,fill:TXT});$('#idea-gapsay').textContent=g+' cents apart'}
const both=()=>withStrokes('bronze',()=>{const g=+$('#idea-gap').value;strike(spec,291,.07);strike(spec,291*2**(g/1200),.07)});
$('#idea-gap').oninput=curve;$('#idea-gap').onchange=both;$('#idea-both').onclick=both;$$('#idea-spec button').forEach(b=>b.onclick=()=>{press($$('#idea-spec button'),b);spec=b.dataset.s;curve();both()});curve();
// tunings
const T=[['Kyahi Kanyut Mesem, Solo',[0,223,476,712,937,1200],291,'saron'],['Madu Kentir, Jogjakarta',[0,240,482,711,931,1199],270,'saron'],['A piano, any piano',[0,100,200,300,400,500,600,700,800,900,1000,1100,1200],291,'harm']];
{const s=$('#idea-ruler');T.forEach(([n,t],r)=>{const y=70+r*95;el(s,'text',{x:20,y:y-28,class:'on'},n);el(s,'line',{x1:20,x2:980,y1:y,y2:y,stroke:LINE});t.forEach(c=>el(s,'line',{x1:20+c*.8,x2:20+c*.8,y1:y-14,y2:y+14,stroke:r<2?AMB:DIM,'stroke-width':r<2?5:2}))});
T.forEach(([n,t,f,k])=>{const b=document.createElement('button');b.textContent='Play '+n.split(',')[0].replace('A p','the p');b.onclick=()=>withStrokes('bronze',()=>(k==='harm'?[0,200,500,700,900,1200]:t).forEach((c,i)=>strike(k,f*2**(c/1200),.09,1.6,i*.42)));$('#idea-tunes').append(b)})}
// ring
const LINEN=[1,0,1,-1,1,0,1,2,3,2,1,0,2,1,0,-1],hz=n=>{const o=Math.floor(n/5),i=n-5*o;return 291*2**((T[0][1][i]+1200*o)/1200)};
let face='gong',at=-1,sub=0;const pace=()=>.33*2**(+$('#idea-pace').value/100*2.3),fills=()=>{let m=1;while(pace()/m>.36&&m<16)m*=2;return m};
function ring(){const s=$('#idea-ring');s.replaceChildren();const m=fills();el(s,'circle',{cx:300,cy:300,r:215,fill:'none',stroke:LINE});
 const P=(i,r)=>{const a=(i+1)/16*2*Math.PI;return[300+r*Math.sin(a),300-r*Math.cos(a)]};
 for(let i=0;i<16*m;i++){const[x,y]=P(i/m,180);el(s,'circle',{cx:x,cy:y,r:3,fill:at>=0&&i===(at*m+sub)?TXT:'#6b5a3a'})}
 for(let i=0;i<16;i++){const[x,y]=P(i,215),g=i===15,heavy=face==='one'?i===0:g;el(s,'circle',{cx:x,cy:y,r:heavy?30:i%4===(face==='one'?0:3)?17:11,fill:i===at?TXT:heavy?AMB:'#5b4a2c'});const[a,b]=P(i,268);el(s,'text',{x:a,y:b+5,'text-anchor':'middle',class:heavy?'on':''},face==='one'?i+1:g?'gong':15-i)}
 $('#idea-facesay').textContent=face==='one'?'Every note is still correct. The weight has gone to the front, where a bar puts it, and the gong is number sixteen.':'Each number is how many notes are left. The players in the program count like this.';
 $('#idea-fillsay').textContent=`The quick player has room for ${m} to each note of the line.`}
function step(){const m=fills();if(sub>=m)sub=0;if(sub===0){at=(at+1)%16;strike('saron',hz(LINEN[at]),.08,2.2);if(at===15)strike('gong',72.75,.16,7)}
 strike('saron',4*hz(LINEN[(at+(sub>>1)%2)%16]),.018,.6);ring();playing=setTimeout(()=>{sub++;if(sub>=fills())sub=0;step()},pace()/m*1000)}
$('#idea-play').onclick=()=>withStrokes('bronze',()=>{if(playing)return stop();at=-1;sub=0;$('#idea-play').textContent='Stop';step()});$('#idea-pace').oninput=ring;$$('#idea-face button').forEach(b=>b.onclick=()=>{press($$('#idea-face button'),b);face=b.dataset.f;ring()});ring();
// lid
const LID=[['Round the string',560,150,'Its brightness is outside, in the bridge. Its swell is outside, in the reed. What is inside is any string.'],['And the bridge',560,390,'Now it buzzes. It still has no reason to swell, because the reed is on the other side of the lid.'],['And the reed',300,650,'The strings press on the reed and the reed wakes the strings. That is most of it, and it is no longer a string you have in there.'],['And you',40,910,'Now nothing is missing, and the box is the music. A lid that leaves nothing out has no name to give you.']];let lid=0;
function drawLid(){const s=$('#idea-lid');s.replaceChildren();const[,x,w,say]=LID[lid];el(s,'rect',{x,y:60,width:w,height:190,rx:14,fill:'#1d1a1a',stroke:COR,'stroke-width':2});
 const N=[['your breath',115],['reed',375],['string',635],['bridge',875]],inside=c=>c>x&&c<x+w;
 const arr=(a,b,y,t)=>{const cut=inside(a)!==inside(b),c=cut?COR:'#666',d=a<b?1:-1;el(s,'line',{x1:a+d*62,x2:b-d*62,y1:y,y2:y,stroke:c,'stroke-width':cut?3:1.5});el(s,'path',{d:`M${b-d*62} ${y}l${-d*11} -6v12z`,fill:c});el(s,'text',{x:(a+b)/2,y:y<150?y-14:y+27,'text-anchor':'middle',class:cut?'on':''},t)};
 arr(115,375,155,'blows');arr(375,635,130,'wakes');arr(635,375,180,'holds down');arr(635,875,130,'touches');arr(875,635,180,'clicks');
 N.forEach(([n,c])=>el(s,'text',{x:c,y:160,'text-anchor':'middle',class:inside(c)?'on':'',style:'font-size:20px'},n));el(s,'text',{x:x+4,y:45,style:'fill:'+COR},'[pd string]');$('#idea-lidsay').textContent=say}
LID.forEach(([n],i)=>{const b=document.createElement('button');b.textContent=n;b.setAttribute('aria-pressed',!i);b.onclick=()=>{press($$('#idea-lids button'),b);lid=i;drawLid()};$('#idea-lids').append(b)});drawLid();
// envelopes, the right one measured
{const s=$('#idea-adsr');el(s,'path',{d:'M20 200L70 40L130 100H310L440 200',fill:'none',stroke:TXT,'stroke-width':3});[['A',45],['D',100],['S',220],['R',380]].forEach(([t,x])=>el(s,'text',{x,y:30,'text-anchor':'middle'},t));el(s,'path',{d:'M20 235H310',stroke:DIM,'stroke-width':8});el(s,'text',{x:20,y:258},'finger down');el(s,'text',{x:325,y:241},'up');
 const r=[.1552,.137,.1144,.097,.0823,.0668,.0548,.0445,.0352,.028,.0228,.0189,.0165,.0143,.0129,.0111,.0097,.0088,.008,.0072,.0065,.0059,.0054,.0049,.0044,.004],c=[215,208,209,213,210,226,234,257,288,319,400,477,555,601,578,480,495,474,478,440,435,389,382,370,316,252],q=$('#idea-real');
 const path=(v,lo,hi)=>v.map((y,i)=>(i?'L':'M')+(20+i*17.6)+' '+(200-(y-lo)/(hi-lo)*160)).join('');el(q,'path',{d:path(r,0,.1552),fill:'none',stroke:TXT,'stroke-width':2,opacity:.6});el(q,'path',{d:path(c,200,601),fill:'none',stroke:COR,'stroke-width':3});
 el(q,'path',{d:'M20 235H30',stroke:DIM,'stroke-width':8});el(q,'text',{x:20,y:258},'plucked');el(q,'text',{x:20+13*17.6,y:30,'text-anchor':'middle'},'1.3 s')}
// cords
const PL=[[-.5,-.78],[0,-.6],[.5,-.42],[-.4,-.25],[.08,-.02],[-.42,.25],[.52,.32],[-.06,.5],[.3,.8]].map(([x,y])=>[310+x*480,280-y*300]);
const TIED=[[0,1],[1,3],[3,4],[4,5],[5,7],[7,8],[8,7],[7,6],[6,5],[5,4],[4,3],[3,2],[2,1],[1,0]];let mode='tied',worn={},last=null,then=0,raf=0;
function cords(){const s=$('#idea-cords');s.replaceChildren();const th=(a,b,o,w)=>{const[x,y]=PL[a],[u,v]=PL[b];if(a===b)return el(s,'circle',{cx:x,cy:y-17,r:15,fill:'none',stroke:COR,opacity:o,'stroke-width':w});el(s,'path',{d:`M${x} ${y}Q${(x+u)/2-(v-y)*.15} ${(y+v)/2+(u-x)*.15} ${u} ${v}`,fill:'none',stroke:COR,opacity:o,'stroke-width':w})};
 if(mode==='tied')TIED.forEach(([a,b])=>th(a,b,.75,2.5));if(mode==='all')for(let a=0;a<9;a++)for(let b=0;b<9;b++)th(a,b,.6,2);if(mode==='worn')for(const k in worn){const[a,b]=k.split('-');th(+a,+b,worn[k],1+5*worn[k])}
 PL.forEach(([x,y],i)=>el(s,'circle',{cx:x,cy:y,r:i===1?13:9,fill:i===last&&mode==='worn'?TXT:'#ffe0bd'}))}
const SAY={tied:'Fourteen cords. You can see one road up and another down.',all:'Nine tones, and eighty one ways to go on from them, staying put included. Everything is drawn, and nothing is said.',worn:'Move over the tones. Nobody ties these. They are thick where you keep going, and gone where you have stopped.'};
function fade(t){const d=Math.min(.1,(t-then)/1000);then=t;for(const k in worn){worn[k]*=Math.exp(-d/5);if(worn[k]<.05)delete worn[k]}cords();raf=mode==='worn'&&Object.keys(worn).length?requestAnimationFrame(fade):0}
const wake=()=>{if(!raf){then=performance.now();raf=requestAnimationFrame(fade)}};
function visit(i){if(i===last)return;if(last!=null){const k=last+'-'+i;worn[k]=Math.min(1,(worn[k]||0)+.45)}last=i;wake()}
$('#idea-cords').addEventListener('pointermove',e=>{if(mode!=='worn')return;const s=$('#idea-cords'),p=new DOMPoint(e.clientX,e.clientY).matrixTransform(s.getScreenCTM().inverse());const i=PL.findIndex(([x,y])=>Math.hypot(x-p.x,y-p.y)<34);if(i>=0)visit(i)});
$$('#idea-cordb button').forEach(b=>b.onclick=()=>{press($$('#idea-cordb button'),b);mode=b.dataset.c;$('#idea-cordsay').textContent=SAY[mode];if(mode==='worn'){worn={};last=null;[1,3,4,5,4,3,4,5,7,6,5].forEach(visit)}cords()});$('#idea-cordsay').textContent=SAY.tied;cords();
// ground: chance of being home exactly on sam, worked back from it
const W=Array.from({length:9},()=>Array(9).fill(0));TIED.forEach(([a,b])=>W[a][b]=1);const CH=[Array(9).fill(0)];CH[0][1]=1;for(let l=1;l<=16;l++)CH.push(W.map(r=>{const n=r.reduce((a,b)=>a+b);return r.reduce((t,w,j)=>t+w*CH[l-1][j],0)/n}));
let trail=[1];function ground(){const s=$('#idea-ground');s.replaceChildren();const X=m=>110+m*53,Y=t=>370-t*42;const can=Array.from({length:17},()=>Array(9).fill(false));can[0][1]=true;for(let m=0;m<16;m++)for(let a=0;a<9;a++)if(can[m][a])TIED.forEach(([p,q])=>{if(p===a)can[m+1][q]=true});
 for(let m=0;m<=16;m++)for(let t=0;t<9;t++){const ok=can[m][t]&&CH[16-m][t]>0;el(s,'circle',{cx:X(m),cy:Y(t),r:ok?9:3,fill:ok?'#7d4a45':'#333'})}
 el(s,'path',{d:trail.map((t,m)=>(m?'L':'M')+X(m)+' '+Y(t)).join(''),fill:'none',stroke:COR,'stroke-width':4,'stroke-linejoin':'round'});const m=trail.length-1;el(s,'circle',{cx:X(m),cy:Y(trail[m]),r:11,fill:TXT});el(s,'text',{x:88,y:Y(1)+5,'text-anchor':'end',class:'on'},'home');el(s,'text',{x:X(0),y:410,'text-anchor':'middle'},'sam');el(s,'text',{x:X(16),y:410,'text-anchor':'middle',class:'on'},'sam')}
let walking=0;const sing=(r,sec)=>playAt('sitar',293.7*r,{when:audio().currentTime+.02,gain:.42,lasts:sec});$('#idea-walk').onclick=()=>withStrokes('sitar',()=>{clearInterval(walking);trail=[1];ground();const F=[.75,1,1.125,1.2,1.333,1.5,1.667,1.8,2];sing(1,2);walking=setInterval(()=>{const h=trail.at(-1),l=16-trail.length,o=W[h].map((w,j)=>w*CH[l][j]);let r=Math.random()*o.reduce((a,b)=>a+b),j=0;while(j<8&&(r-=o[j])>=0)j++;trail.push(j);sing(F[j],1.6);ground();if(trail.length===17){clearInterval(walking);$('#idea-walksay').textContent='Home, on sam. Set out again, and it is another way.'}},380)});ground();
// Whatever plays here stops when its room or its card is put away.
const quiet=()=>{stop();clearInterval(walking);$$('.card-idea audio').forEach(a=>a.pause())};
$$('.card-idea').forEach(room=>{const seen=new MutationObserver(()=>{if(room.closest('[hidden]'))quiet()});for(let e=room;e&&e.id!=='cards';e=e.parentElement)seen.observe(e,{attributeFilter:['hidden']})});
export { el, press };
bring($('.card-idea[data-idea="gamelan"]'),'bronze');bring($('.card-idea[data-idea="sympathy"]'),'sitar');
