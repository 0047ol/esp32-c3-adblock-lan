/* Tab-scoped management login. Public data reads stay independent. */
'use strict';
(() => {
  const button=document.getElementById('logoutButton');
  let token='';
  try{token=sessionStorage.getItem('c3-tab-session')||'';}catch(_){}
  const originalFetch=window.fetch.bind(window);
  let leaving=false;
  function forget(){token='';try{sessionStorage.removeItem('c3-tab-session');}catch(_){}}
  window.fetch=async function(input,options={}){
    const url=new URL(typeof input==='string'?input:input.url,location.href);
    const local=url.origin===location.origin&&!url.pathname.startsWith('/data/');
    if(local&&token){
      const headers=new Headers(options.headers||(input instanceof Request?input.headers:undefined));
      headers.set('X-C3-Session',token);options={...options,headers};
    }
    const response=await originalFetch(input,options);
    if(local&&response.status===401&&token&&!leaving){
      leaving=true;forget();location.replace('/');
    }
    return response;
  };
  button.addEventListener('click',async()=>{
    if(button.disabled||leaving)return;
    if(window.DataCard?.hasDraft()&&!await PageDialog.confirm(tr("退出登录会丢弃当前接口未保存的修改。确定退出吗？"),{title:tr("退出登录"),accept:tr("退出登录"),danger:true}))return;
    button.disabled=true;
    try{
      if(typeof window.previewLogout==='function'){forget();window.previewLogout();return;}
      const response=await originalFetch('/logout',{method:'POST',headers:{'X-Requested-With':'c3-adblock','X-C3-Session':token},cache:'no-store',signal:AbortSignal.timeout(7000)});
      if(!response.ok&&response.status!==401)throw Error('HTTP '+response.status);
      leaving=true;forget();location.replace('/');
    }catch(error){
      let message=document.getElementById('logoutMessage');
      if(!message){message=document.createElement('span');message.id='logoutMessage';message.className='message';button.after(message);}
      setFeedback('logoutMessage',tr("退出未完成，请重试：")+feedbackError(error),'error');
    }finally{button.disabled=false;}
  });
  // A page restored from the back/forward cache must recheck its revoked session.
  window.addEventListener('pageshow',async event=>{
    if(!event.persisted||!token)return;
    try{await fetch('/stats.json',{cache:'no-store'});}catch(_){}
  });
})();
