function iconMarkup(name){
  const paths={
    logout:'<path d="M9 4H4v16h5M14 8l4 4-4 4M8 12h12"/>',
    search:'<circle cx="10.5" cy="10.5" r="6.5"/><path d="m16 16 4.5 4.5"/>',
    close:'<path d="m6 6 12 12M18 6 6 18"/>',
    remove:'<path d="M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 10v7m4-7v7"/>',
    refresh:'<path d="M20 5v6h-6M4 19v-6h6M6.1 7a7 7 0 0 1 11.6-1.7L20 8M4 16l2.3 2.7A7 7 0 0 0 17.9 17"/>',
    power:'<path d="M12 2v10M6.3 5.7a8 8 0 1 0 11.4 0"/>',
    edit:'<path d="m16 3 5 5-12 12-6 1 1-6L16 3ZM13 6l5 5"/>',
    plus:'<path d="M12 5v14M5 12h14"/>',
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
setIconButton('logoutButton','logout',tr("退出登录"));
const form=document.getElementById('datasetCreateForm');
setIconButton('datasetCreateToggle',form.hidden?'plus':'close',form.hidden?tr("新建接口"):tr("收起接口表单"));
}
renderIconLabels();
