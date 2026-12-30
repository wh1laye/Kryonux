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
+'.gate{position:fixed;inset:0;z-index:9999;display:flex;align-items:center;justify-content:center;padding:20px;color:#dcdfe3;font:15px/1.6 -apple-system,"Segoe UI",Roboto,sans-serif;background:#17191c}'
+'.gate .b{display:flex;flex-direction:column;align-items:center;gap:14px;text-align:center}'
+'.gate p{margin:0;font-size:18px;font-weight:600}'
+'.gate small{color:#969da6;font-size:13px}'
+'.gate #gw{min-height:65px;display:flex;align-items:center;justify-content:center}';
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
g.setAttribute('lang','en');
g.innerHTML='<div class="b"><p>Security check</p><div id="gw"></div><small>This takes a couple of seconds</small></div>';
d.body.appendChild(g);
var s=d.createElement('script');
s.src='https://challenges.cloudflare.com/turnstile/v0/api.js?render=explicit';
s.async=true;
s.onload=function(){
window.turnstile.render('#gw',{sitekey:KEY,callback:ok,language:'en',theme:'dark'});
};
d.head.appendChild(s);
}
if(d.body)build();
else d.addEventListener('DOMContentLoaded',build);
})();
