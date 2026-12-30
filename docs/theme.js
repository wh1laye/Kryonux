(function(){
var d=document,h=d.documentElement,change=null;
var SUN='<svg viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="4"/><path d="M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9l2.1 2.1M17 17l2.1 2.1M19.1 4.9L17 7M7 17l-2.1 2.1"/></svg>';
var MOON='<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M20 14.5A8 8 0 0 1 9.5 4a8 8 0 1 0 10.5 10.5z"/></svg>';
var CP='<svg viewBox="0 0 24 24" aria-hidden="true"><rect x="9" y="9" width="11" height="11" rx="2"/><path d="M5 15V6a2 2 0 0 1 2-2h9"/></svg>';
var CK='<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M5 12.5l4.5 4.5L19 7.5"/></svg>';
function ls(k){try{return localStorage.getItem(k)}catch(e){return null}}
function ss(k,v){try{localStorage.setItem(k,v)}catch(e){}}
try{['uits','tauto','grad','acc','glass','gls','rd','mor','sptab','sec'].forEach(function(k){localStorage.removeItem(k)})}catch(e){}
function get(){return ls('theme')==='light'?'light':'dark'}
function lang(){return ls('lang')==='ru'?'ru':'en'}
function L(r,e){return lang()==='en'?e:r}
function paint(){
  var t=d.getElementById('tb'),g=d.getElementById('lb');
  if(t){var light=get()==='light';t.innerHTML=light?MOON:SUN;t.title=light?L('тёмная тема','Dark theme'):L('светлая тема','Light theme');t.setAttribute('aria-label',t.title)}
  if(g){
    g.innerHTML='<span'+(lang()==='ru'?' class="on"':'')+'>RU</span><span'+(lang()==='en'?' class="on"':'')+'>EN</span>';
    g.title=L('переключить на английский','Switch to Russian');g.setAttribute('aria-label',g.title);
  }
}
function theme(){h.setAttribute('data-theme',get());var m=d.querySelector('meta[name="theme-color"]');if(m)m.content=get()==='light'?'#ffffff':'#17191c';paint()}
function set(t){ss('theme',t==='light'?'light':'dark');theme();if(change)change()}
function docLinks(){
  var ru=lang()==='ru';
  [].forEach.call(d.querySelectorAll('a[href*="github.com/wh1laye/Kryonux/blob/"]'),function(a){
    var m=a.getAttribute('href').match(/^([^?#]*?)(\.ru)?\.md([?#].*)?$/);
    if(m)a.setAttribute('href',m[1]+(ru?'.ru':'')+'.md'+(m[3]||''));
  });
}
function afterLang(){docLinks();paint();window.dispatchEvent(new Event('kryonuxlang'))}
function setLang(l){if(l!=='ru'&&l!=='en')return;ss('lang',l);afterLang();if(change)change()}
function copy(s,done){
  function fb(){var a=d.createElement('textarea');a.value=s;a.style.position='fixed';a.style.opacity='0';d.body.appendChild(a);a.select();try{d.execCommand('copy');done&&done()}catch(e){}a.remove()}
  if(navigator.clipboard&&navigator.clipboard.writeText)navigator.clipboard.writeText(s).then(done,fb);else fb();
}
window.KryonuxTheme={get:get,set:set,getLang:lang,setLang:setLang,copy:copy,
  get onChange(){return change},set onChange(f){change=f},
  pack:function(){return {t:get(),l:lang(),ts:0}},ts:function(){return 0},apply:function(){},unlock:function(){}};
theme();
function btn(id,cls,fn){var b=d.createElement('button');b.id=id;b.type='button';b.className=cls;b.setAttribute('data-noi','');b.onclick=fn;return b}
function mount(){
  var n=d.querySelector('.hl');
  if(!n||d.getElementById('tb'))return;
  var w=d.createElement('div');w.className='sw';
  w.appendChild(btn('lb','swl',function(){setLang(lang()==='en'?'ru':'en')}));
  w.appendChild(btn('tb','swt',function(){set(get()==='light'?'dark':'light')}));
  n.parentNode.appendChild(w);
  paint();
}
function addCopy(pre){
  if(pre.dataset.cp||pre.classList.contains('code'))return;
  pre.dataset.cp='1';
  var w=d.createElement('div');w.className='cw';pre.parentNode.insertBefore(w,pre);w.appendChild(pre);
  var b=d.createElement('button');b.type='button';b.className='cpb';b.innerHTML=CP;b.title=L('копировать','Copy');b.setAttribute('aria-label',b.title);
  b.onclick=function(){copy(pre.innerText.replace(/\n$/,''),function(){b.innerHTML=CK;setTimeout(function(){b.innerHTML=CP},1500)})};
  w.appendChild(b);
}
function scan(){var m=d.querySelector('main');if(m)[].forEach.call(m.querySelectorAll('pre'),addCopy)}
function spy(){
  var toc=d.querySelector('.toc');if(!toc)return;
  var links={};
  [].forEach.call(toc.querySelectorAll('a[href^="#"]'),function(a){links[a.getAttribute('href').slice(1)]=a});
  var heads=[].filter.call(d.querySelectorAll('main h2[id],main h3[id]'),function(x){return links[x.id]});
  if(!heads.length)return;
  function mark(){var id=heads[0].id,i,k;for(i=0;i<heads.length;i++)if(heads[i].getBoundingClientRect().top<=110)id=heads[i].id;for(k in links)links[k].classList.toggle('on',k===id)}
  window.addEventListener('scroll',function(){requestAnimationFrame(mark)},{passive:true});mark();
}
function menu(open){
  var b=d.getElementById('ob'),m=d.getElementById('om');if(!b||!m)return;
  m.hidden=!open;b.setAttribute('aria-expanded',open?'true':'false');
  if(!open)return;
  var r=b.getBoundingClientRect(),w=m.offsetWidth,x=Math.max(12,Math.min(r.left+r.width/2-w/2,h.clientWidth-w-12));
  m.style.right='auto';m.style.left=Math.round(x)+'px';m.style.top=Math.round(r.bottom+6)+'px';
}
d.addEventListener('click',function(e){
  var b=e.target.closest?e.target.closest('#ob'):null,m=d.getElementById('om');
  if(b){menu(m&&m.hidden);return}
  if(m&&!m.hidden)menu(false);
});
d.addEventListener('keydown',function(e){if(e.key==='Escape')menu(false)});
window.addEventListener('storage',function(e){if(e.key==='theme')theme();else if(e.key==='lang')afterLang()});
function boot(){
  mount();docLinks();scan();spy();
  var m=d.querySelector('main');
  if(m&&window.MutationObserver)new MutationObserver(scan).observe(m,{childList:true,subtree:true});
}
if(d.readyState==='loading')d.addEventListener('DOMContentLoaded',boot);else boot();
})();
