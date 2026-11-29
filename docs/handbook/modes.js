(function(){
var d=document,h=d.documentElement;
var kx=d.getElementById('kryonux'),lx=d.getElementById('linux');
if(!kx||!lx)return;
var KEY='hbdoc';
var tocs=[].slice.call(d.querySelectorAll('.toc[data-doc]'));
var btns=[].slice.call(d.querySelectorAll('.hbm button'));
var lt={},lh=[].slice.call(lx.querySelectorAll('h2[id]')),cur=null,busy=false,mode=null;
[].forEach.call(d.querySelectorAll('.toc[data-doc="linux"] a[href^="#"]'),function(a){lt[a.getAttribute('href').slice(1)]=a});
function stored(){try{var v=localStorage.getItem(KEY);return v==='linux'||v==='kryonux'?v:null}catch(e){return null}}
function save(m){try{localStorage.setItem(KEY,m)}catch(e){}}
function fromHash(){
  if(!location.hash)return null;
  var el=null;
  try{el=d.getElementById(decodeURIComponent(location.hash.slice(1)))}catch(e){}
  if(!el)return null;
  if(lx.contains(el))return 'linux';
  if(kx.contains(el))return 'kryonux';
  return null;
}
function track(){
  busy=false;
  if(lx.hidden)return;
  var id=lh.length?lh[0].id:null;
  for(var i=0;i<lh.length;i++){if(lh[i].getBoundingClientRect().top<=140)id=lh[i].id}
  if(id===cur)return;
  cur=id;
  [].forEach.call(d.querySelectorAll('.toc[data-doc="linux"] li.open'),function(li){li.classList.remove('open')});
  var a=lt[id];
  if(a&&a.parentElement)a.parentElement.classList.add('open');
}
function apply(m){
  mode=m;
  kx.hidden=m!=='kryonux';
  lx.hidden=m!=='linux';
  tocs.forEach(function(t){t.hidden=t.getAttribute('data-doc')!==m});
  btns.forEach(function(b){
    var on=b.getAttribute('data-m')===m;
    b.classList.toggle('on',on);
    b.setAttribute('aria-pressed',on?'true':'false');
  });
  h.setAttribute('data-doc',m);
  cur=null;
  track();
  window.dispatchEvent(new Event('hbmode'));
  window.dispatchEvent(new Event('scroll'));
}
function set(m){
  if(m===mode)return;
  save(m);
  apply(m);
  try{history.replaceState(null,'',location.pathname+location.search)}catch(e){}
  window.scrollTo(0,0);
}
btns.forEach(function(b){b.addEventListener('click',function(){set(b.getAttribute('data-m'))})});
window.addEventListener('hashchange',function(){
  var m=fromHash();
  if(m&&m!==mode){save(m);apply(m)}
});
window.addEventListener('scroll',function(){if(!busy){busy=true;requestAnimationFrame(track)}},{passive:true});
if(window.innerWidth<860){
  var td=d.querySelector('.toc[data-doc="linux"] details');
  if(td)td.open=false;
}
apply(fromHash()||stored()||'kryonux');
})();
