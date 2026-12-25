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
+'.gate{position:fixed;inset:0;z-index:9999;display:flex;align-items:center;justify-content:center;padding:24px;background:radial-gradient(60% 50% at 50% 40%,#d9efff,#f7fbff);color:#10202c;font:400 15px/1.5 system-ui,sans-serif}'
+'.gate .b{width:min(340px,100%);box-sizing:border-box;padding:28px 20px;text-align:center;border-radius:28px;background:#eef6fc;box-shadow:0 0 56px -8px rgba(60,170,255,.5)}'
+'.gate p{margin:0 0 4px;font-size:17px;font-weight:600}'
+'.gate small{display:block;margin-bottom:16px;opacity:.65;font-size:14px}'
+'.gate #gw{min-height:65px;display:flex;justify-content:center}'
+'@media(prefers-color-scheme:dark){.gate{background:radial-gradient(60% 50% at 50% 40%,#0f2a40,#07121c);color:#e9f8ff}.gate .b{background:#112232}}';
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
