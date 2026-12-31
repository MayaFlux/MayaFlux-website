// @ts-nocheck
// The figures of the idea behind "Late for what?".
import { el, press } from './card-ideas.js';
import { audio, bring, play, playOne, withStrokes } from './strokes.js';
const $=s=>document.querySelector(s),$$=s=>[...document.querySelectorAll(s)];
const MINT='#9fd8c0',DIM='#a7a7a7',LINE='#3a3a3a',TXT='#f4f2ef',PARTS=[.22,.34,.44],BEAT=.577,AIR=.08;
// The skins of the programs, four takes of each touch, and three of the second one's
const hit=(how,when,gain=.9)=>playOne(how,how.startsWith('second')?3:4,{when,gain});
// One player at a time. Strokes are laid out a little ahead, and the drawing follows the sound.
let going=null;
function halt(){if(!going)return;clearInterval(going.timer);cancelAnimationFrame(going.raf);going.button.textContent='Play';const{draw}=going;going=null;draw(-1)}
function run(button,next,draw){if(going?.button===button)return halt();halt();const c=audio(),lit=[];let t=c.currentTime+.08,n=0;button.textContent='Stop';
 const ahead=()=>{if(t<c.currentTime)t=c.currentTime+.05;while(t<c.currentTime+.2){lit.push([t,n%6]);t+=next(n%6,t);n++}};
 const look=()=>{while(lit.length>1&&lit[1][0]<=c.currentTime)lit.shift();if(lit.length&&lit[0][0]<=c.currentTime)draw(lit[0][1]);if(going)going.raf=requestAnimationFrame(look)};
 going={button,draw};ahead();going.timer=setInterval(ahead,50);look()}
const touch=i=>i===0?'bass':i%3===2?'slap':'tone';
// the beat, and what is done to it
let way='played',off=Array(6).fill(0);
const SAYS={played:'22, 34 and 44 parts in a hundred. That is the average Rainer Polak measured from the jembe of Jeli Madi Kuyate, recorded in 1995. Nothing here is early or late.',grid:'Now two strokes in three are early: the second by 65 thousandths of a second, the third by 62. They will be early by exactly that much in the next beat, and in the one after.',correct:'Nothing is early any more, and it is a different rhythm.',human:'Every stroke has been pushed a little, at random. It is called human because it is not exact.'};
const starts=()=>{const p=way==='played'||way==='grid'?PARTS:[1/3,1/3,1/3];return[0,1].flatMap(b=>p.map((_,i)=>b+p.slice(0,i).reduce((a,c)=>a+c,0))).map((s,i)=>s+(way==='human'?off[i]:0))};
function beat(at=-1){const s=$('#idea-beat');s.replaceChildren();const X=v=>30+v*470,S=starts();
 if(way!=='played')for(let i=0;i<=6;i++){el(s,'line',{x1:X(i/3),x2:X(i/3),y1:24,y2:206,stroke:way==='grid'?TXT:LINE,'stroke-dasharray':'3 6'})}
 S.forEach((v,i)=>{const w=(S[i+1]??2)-v;el(s,'rect',{x:X(v),y:70,width:Math.max(0,w*470-6),height:90,rx:5,fill:i===at?MINT:i%3?'#27443a':'#35614f'});if(way==='played')el(s,'text',{x:X(v)+(w*470-6)/2,y:121,'text-anchor':'middle',class:'on',style:i===at?'fill:#111':''},Math.round(w*100));
  if(way==='grid'&&i%3){const g=X(i/3);el(s,'path',{d:`M${g} 182H${X(v)+9}`,stroke:MINT,'stroke-width':3});el(s,'path',{d:`M${X(v)} 182l11 -6v12z`,fill:MINT});el(s,'text',{x:(g+X(v))/2,y:226,'text-anchor':'middle',class:'on'},i%3===1?'65 early':'62 early')}});
 [0,1].forEach(b=>el(s,'text',{x:X(b),y:52},'beat'));$('#idea-beatsay').textContent=SAYS[way]}
const stir=()=>{off=off.map((_,i)=>i?(Math.random()-.5)*.09:0)};
$('#idea-beatplay').onclick=()=>withStrokes('drums',()=>run($('#idea-beatplay'),(i,t)=>{if(!i&&way==='human')stir();const S=starts();hit(touch(i),t);return((S[i+1]??2)-S[i])*BEAT},beat));
$$('#idea-beats button').forEach(b=>b.onclick=()=>{press($$('#idea-beats button'),b);way=b.dataset.b;if(way==='human')stir();beat()});beat();
// room for a second one
const quick=()=>BEAT-(+$('#idea-roompace').value/100)*.227,hole=i=>quick()*PARTS[i%3]-2*AIR;
function room(at=-1){const s=$('#idea-room');s.replaceChildren();let x=30;const k=940/(2*BEAT);
 for(let i=0;i<6;i++){const w=quick()*PARTS[i%3]*k,h=hole(i)*k;el(s,'rect',{x,y:60,width:w-3,height:100,rx:5,fill:'#1d2622'});if(h>0){el(s,'rect',{x:x+AIR*k,y:60,width:h,height:100,fill:MINT,opacity:i===at?1:.55})}
  el(s,'line',{x1:x,x2:x,y1:40,y2:180,stroke:i===at?TXT:DIM,'stroke-width':i===at?6:3});x+=w}
 el(s,'text',{x:30,y:212},'a stroke of the first one');const n=[0,1,2].filter(i=>hole(i)>0).length;
 $('#idea-roomsay').textContent=n===2?'Lit is where there is room. The long gap has plenty, the middle one a sliver, the short one none.':n===1?'The middle gap has closed. One place left in every beat.':'Shut. The second one has stopped, and nobody sent them away.'}
$('#idea-roomplay').onclick=()=>withStrokes('drums',()=>run($('#idea-roomplay'),(i,t)=>{const g=quick()*PARTS[i%3];hit(touch(i),t);if(hole(i)>0){hit('second-high',t+AIR,.7);if(hole(i)>.03)hit('second-low',t+g-AIR,1.2)}return g},room));
$('#idea-roompace').oninput=()=>room();room();
// two keys, almost alike
let keys=null;const apart=()=>+$('#idea-apart').value;
function wave(){const s=$('#idea-wave');s.replaceChildren();const d=apart();el(s,'text',{x:10,y:22},'written down');
 [36,66].forEach((y,i)=>el(s,'rect',{x:10,y,width:600,height:18,rx:4,fill:i?'#35614f':'#27443a'}));el(s,'text',{x:10,y:132},'heard, for one second');
 let up='',down='';for(let i=0;i<=600;i+=2){const a=70*Math.abs(Math.cos(Math.PI*d*i/600));up+=(i?'L':'M')+(10+i)+' '+(230-a).toFixed(1);down='L'+(10+i)+' '+(230+a).toFixed(1)+down}
 el(s,'path',{d:up+down+'Z',fill:MINT,opacity:.8});$('#idea-pairsay').textContent=d?`${d} ${d===1?'wave':'waves'} in a second. One key at 600, the other at ${600+d}.`:'The same. It stands still.'}
const hush=()=>{keys?.forEach(k=>k.stop());keys=null},bent=()=>(600+apart())/600;
$('#idea-pair').onclick=()=>withStrokes('drums',()=>{hush();const when=audio().currentTime+.02;keys=[1,bent()].map(rate=>play('key-600',{when,gain:.2,rate}))});
$('#idea-apart').oninput=()=>{wave();keys?.[1].playbackRate.setTargetAtTime(bent(),audio().currentTime,.03)};wave();
// Whatever plays here stops when its room or its card is put away.
{const home=$('.card-idea[data-idea="pulse"]'),seen=new MutationObserver(()=>{if(home.closest('[hidden]')){halt();hush()}});bring(home,'drums');for(let e=home;e&&e.id!=='cards';e=e.parentElement)seen.observe(e,{attributeFilter:['hidden']})}
