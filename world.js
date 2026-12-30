const byId=id=>document.getElementById(id);
const cube=byId('cube'), solid=byId('solid'), hint=byId('friend');
const motion=matchMedia('(prefers-reduced-motion: reduce)');
const friends=[
 ['Fox','#ff7526',['xx......xx','xao....oax','xoooooooox','oooooooooo','oxwoooowxo','oxxooooxxo','wwoowwooww','.wwwxxwww.','..wwwwww..']],
 ['Little owl','#59baff',['o........o','ooo....ooo','oooooooooo','owwwowwwwo','owxxwwxxwo','owxxwwxxwo','ooowywoooo','..ooyooo..','...owwo...']],
 ['Hare','#fff2d3',['.oo....oo.','.oa....ao.','.oa....ao.','.oo....oo.','.oooooooo.','ooxooooxoo','ooxooooxoo','ooowaaowoo','.oowwwwoo.']],
 ['Tyrannosaurus','#e44b27',['..oooooo..','.oooooooo.','ooyooooyoo','oxxooooxxo','oooooooooo','ooxooooxoo','xxxxxxxxxx','wxxwxxwxxw','.aooooooa.']]
];
const faces=['rotateY(0deg)','rotateY(90deg)','rotateY(180deg)','rotateY(270deg)','rotateX(90deg)','rotateX(-90deg)'].map((angle,i)=>{
 const side=document.createElement('span');
 side.className='face';side.style.transform=angle+' translateZ(calc(var(--edge) / 2))';
 side.style.filter='brightness('+[1,.84,1,.85,1.25,.68][i]+')';
 side.innerHTML='<i></i>'.repeat(4)+'<img src="gem.svg" alt="">';
 solid.append(side);return side;
});
let yaw=-35,target=yaw,down=null,moved=false,choice=-1,visible=false,frame;
function draw(time=0){
 yaw+=motion.matches?target-yaw:(target-yaw)*.13;
 const float=motion.matches||down?0:Math.sin(time/850)*7;
 solid.style.transform='translateY('+float+'px) rotateX(-23deg) rotateY('+yaw+'deg)';
 if(visible&&(!motion.matches||Math.abs(target-yaw)>.1))frame=requestAnimationFrame(draw);
}
function spin(angle){
 target=angle;
 if(motion.matches)draw();
}
new IntersectionObserver(([entry])=>{visible=entry.isIntersecting;cancelAnimationFrame(frame);draw()}).observe(cube);
motion.addEventListener('change',()=>{cancelAnimationFrame(frame);draw()});
cube.onpointerdown=e=>{
 if(!e.isPrimary||e.button!==0)return;
 down={x:e.clientX,y:e.clientY,yaw,id:e.pointerId};moved=false;
};
cube.onpointermove=e=>{
 if(!down||down.id!==e.pointerId)return;
 const dx=e.clientX-down.x;
 if(!moved){
  const dy=e.clientY-down.y;
  if(Math.max(Math.abs(dx),Math.abs(dy))<(e.pointerType==='mouse'?5:10))return;
  if(Math.abs(dx)<=Math.abs(dy)){down=null;return}
  moved=true;
  cube.setPointerCapture(e.pointerId);
 }
 spin(down.yaw+dx*.8);
};
cube.onpointercancel=cube.onpointerup=cube.onlostpointercapture=e=>{
 if(down?.id===e.pointerId)down=null;
};
cube.onkeydown=e=>{
 if(['ArrowLeft','ArrowRight'].includes(e.key)){
  e.preventDefault();spin(target+(e.key==='ArrowLeft'?-90:90));
 }
};
cube.onclick=e=>{
 if(e.detail&&moved)return;
 choice=(choice+1)%friends.length;
 const [name,color,rows]=friends[choice];
 const angle=Math.round(target/90)*90+90;
 const face=faces[((-angle/90)%4+4)%4];
 const art=document.createElement('canvas');art.width=10;art.height=9;
 const ctx=art.getContext('2d');
 const palette={o:color,x:'#241825',a:'#ff9981',w:'#fff9dd',y:'#ffbf37'};
 rows.forEach((row,y)=>[...row].forEach((c,x)=>{
  if(c!=='.'){ctx.fillStyle=palette[c];ctx.fillRect(x,y,1,1)}
 }));
 face.lastChild.replaceWith(art);spin(angle-14);
 hint.textContent=name+' · Tap for another companion';
};
const modes=[
 ['Lake','Lantern Lake','First-person view of the lake, lodge and fox',byId('detail').textContent],
 ['patrol','Rival patrols','Armed village hunters crossing the meadow','Gather wood, craft a shield and find shelter before sunset. Out in the hills, rival hunting parties are racing you to the relics hidden in crypts.'],
 ['Challenges','Choose a challenge','Challenge menu with preparation times and wave counts','Take two minutes to build in First watch, or spend half an hour preparing for Fort at dusk. Protect the Fort Heart through the last wave, alone or with your team.']
];
const tabs=document.querySelectorAll('.tabs button');
tabs.forEach((tab,i)=>tab.onclick=()=>{
 const [file,label,description,copy]=modes[i];
 tabs.forEach(b=>b.setAttribute('aria-pressed',b===tab));
 byId('shot').src=file+'.webp';byId('shot').alt=description;
 document.querySelector('figcaption').textContent=label+' · In-game screenshot';
 byId('detail').textContent=copy;
});
// The companion in the key art turns to face the visitor.
const spark=document.querySelector('.spark');
const mini=solid.cloneNode(true);
mini.removeAttribute('id');mini.className='mini';
spark.append(mini);
new ResizeObserver(([entry])=>mini.style.setProperty('--edge',entry.contentRect.width+'px')).observe(spark);
const landscape=document.querySelector('.land');
landscape.onpointermove=e=>{
 if(motion.matches||e.pointerType!=='mouse')return;
 const rect=landscape.getBoundingClientRect();
 const x=(e.clientX-rect.left)/rect.width,y=(e.clientY-rect.top)/rect.height;
 mini.style.transform=spark.matches(':hover')?'':'rotateX('+(-40+20*y)+'deg) rotateY('+(-54+26*x)+'deg)';
};
landscape.onpointerleave=()=>mini.style.transform='';
