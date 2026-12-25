(function(){
var KEY="0x4AAAAAAGLC2Z7LGzUdnI3p";
var HOURS=6;
if(!KEY)return;
try{
var t=+localStorage.getItem('cg');
if(t&&Date.now()-t<HOURS*36e5)return;
}catch(e){}
var d=document,h=d.documentElement;
h.classList.add('gl');
var st=d.createElement('style');
st.textContent='.gl body>*:not(.gate){visibility:hidden}.gl{overflow:hidden}'
+'.gate{position:fixed;inset:0;z-index:9999;display:flex;align-items:center;justify-content:center;padding:24px;background:#fff;color:#1b1f24;font:400 15px/1.5 system-ui,sans-serif}'
+'.gate .b{width:min(320px,100%)}'
+'.gate p{margin:0 0 4px;font-size:17px;font-weight:600}'
+'.gate small{display:block;margin-bottom:16px;opacity:.65;font-size:14px}'
+'.gate #gw{min-height:65px}'
+'@media(prefers-color-scheme:dark){.gate{background:#0f1215;color:#e6e8eb}}';
d.head.appendChild(st);
function ok(){
try{localStorage.setItem('cg',String(Date.now()))}catch(e){}
h.classList.remove('gl');
var g=d.querySelector('.gate');
if(g)g.remove();
}
function build(){
var g=d.createElement('div');
g.className='gate';
var ru=/^ru/i.test(navigator.language);
g.setAttribute('lang',ru?'ru':'en');
g.innerHTML='<div class="b"><p>kryonux</p><small>'+(ru?'Проверяем, что вы не бот.':'Checking that you are not a bot.')+'</small><div id="gw"></div></div>';
d.body.appendChild(g);
var s=d.createElement('script');
s.src='https://challenges.cloudflare.com/turnstile/v0/api.js?render=explicit';
s.async=true;
s.onerror=function(){g.querySelector('small').textContent=ru?'Проверка не загрузилась. Обновите страницу.':'The check did not load. Reload the page.';};
s.onload=function(){
window.turnstile.render('#gw',{sitekey:KEY,callback:ok,theme:'auto'});
};
d.head.appendChild(s);
}
if(d.body)build();
else d.addEventListener('DOMContentLoaded',build);
})();
