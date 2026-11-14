/* Small inline SVGs, no icon font or network request. */
'use strict';
function iconMarkup(name){
  const paths={
    logout:'<path d="M9 4H4v16h5M14 8l4 4-4 4M8 12h12"/>',
    search:'<circle cx="10.5" cy="10.5" r="6.5"/><path d="m16 16 4.5 4.5"/>',
    close:'<path d="m6 6 12 12M18 6 6 18"/>',
    remove:'<path d="M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 10v7m4-7v7"/>',
    refresh:'<path d="M20 5v6h-6M4 19v-6h6M6.1 7a7 7 0 0 1 11.6-1.7L20 8M4 16l2.3 2.7A7 7 0 0 0 17.9 17"/>',
    power:'<path d="M12 2v10M6.3 5.7a8 8 0 1 0 11.4 0"/>',
    ban:'<circle cx="12" cy="12" r="9"/><path d="m6 6 12 12"/>',
    allow:'<circle cx="12" cy="12" r="9"/><path d="m7.5 12 3 3 6-6"/>',
    shieldAllow:'<path d="M12 3 4.5 6v5.5c0 4.7 7.5 9.5 7.5 9.5s7.5-4.8 7.5-9.5V6L12 3Z"/><path d="m8.5 12 2.2 2.2 4.8-4.8"/>',
    shieldRemove:'<path d="M12 3 4.5 6v5.5c0 4.7 7.5 9.5 7.5 9.5s7.5-4.8 7.5-9.5V6L12 3Z"/><path d="m9.5 10 5 5m0-5-5 5"/>',
    edit:'<path d="m16 3 5 5-12 12-6 1 1-6L16 3ZM13 6l5 5"/>',
    plus:'<path d="M12 5v14M5 12h14"/>',
    download:'<path d="M12 3v12m-5-5 5 5 5-5M4 16v5h16v-5"/>',
  };
  return '<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">'+paths[name]+'</svg>';
}
function setIconButton(id,name,label){
  const button=document.getElementById(id);
  if(!button)return;
  button.innerHTML=iconMarkup(name);button.classList.add('icon-button');
  button.title=label;button.setAttribute('aria-label',label);
}
function renderIconLabels(){
for(const [id,name,label] of [
  ['logoutButton','logout',tr("退出登录")],
  ['ruleSearchToggle','search',tr("搜索规则")],['clientClear','close',tr("取消选择客户端")],
  ['ruleClear','close',tr("取消选择规则")],['bulkCancel','close',tr("收起批量添加")],
  ['clientSearchToggle','search',tr("搜索客户端")],['clientSearchSubmit','search',tr("搜索客户端")],['ruleSearchSubmit','search',tr("搜索规则")],
  ['clientBan','ban',tr("批量禁用")],['clientUnban','allow',tr("批量解除禁用")],['ruleRemove','remove',tr("删除所选")],
  ['clientWhitelist','shieldAllow',tr("批量加白")],
  ['clientUnwhitelist','shieldRemove',tr("批量移出白名单")],
  ['datasetCreateToggle','plus',tr("新建接口")],['exportBin','download',tr("导出 BIN 名单")],

])setIconButton(id,name,label);
  for(const [id,panel,openLabel,closedLabel] of [
    ['clientSearchToggle','clientSearchPanel',tr("收起客户端搜索"),tr("搜索客户端")],
    ['ruleSearchToggle','ruleSearchPanel',tr("收起搜索"),tr("搜索规则")],
    ['datasetCreateToggle','datasetCreateForm',tr("收起接口表单"),tr("新建接口")],
  ]){const button=document.getElementById(id),target=document.getElementById(panel);if(button&&target)setIconButton(id,target.hidden?(id==='datasetCreateToggle'?'plus':'search'):'close',target.hidden?closedLabel:openLabel);}
}
renderIconLabels();


// Hover help closes on pointer leave. Touch toggles; keyboard focus and Escape work.
for(const help of document.querySelectorAll('.card-help')){
  const trigger=help.querySelector('summary'),content=help.querySelector('.help-content');
  function place(){const rect=trigger.getBoundingClientRect(),width=Math.min(360,innerWidth-32);content.style.width=width+'px';content.style.left=Math.max(16,Math.min(rect.left,innerWidth-width-16))+'px';content.style.top=Math.max(16,Math.min(rect.bottom+8,innerHeight-content.offsetHeight-16))+'px';}
  help.addEventListener('pointerenter',event=>{if(event.pointerType==='mouse'){help.open=true;place();}});
  help.addEventListener('pointerleave',event=>{if(event.pointerType==='mouse')help.open=false;});
  trigger.addEventListener('click',event=>{if(event.detail&&matchMedia('(hover: hover)').matches){event.preventDefault();help.open=true;place();}});
  trigger.addEventListener('focus',()=>{if(trigger.matches(':focus-visible')){help.open=true;place();}});
  help.addEventListener('focusout',event=>{if(!help.contains(event.relatedTarget))help.open=false;});
  help.addEventListener('toggle',()=>{if(help.open)place();});
  document.addEventListener('pointerdown',event=>{if(!help.contains(event.target))help.open=false;});
  document.addEventListener('keydown',event=>{if(event.key==='Escape')help.open=false;});
  window.addEventListener('resize',()=>{help.open=false;});
  window.addEventListener('scroll',()=>{if(help.open){const rect=trigger.getBoundingClientRect();if(rect.bottom<0||rect.top>innerHeight)help.open=false;else place();}},{passive:true});
}
