#pragma once

static const char LOGIN_PAGE[] PROGMEM = R"LOGIN(<!doctype html><html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="color-scheme" content="dark light"><title>C3 AdBlock 登录</title><style>
:root{color-scheme:dark;--bg:#0d1117;--panel:#161b22;--line:#30363d;--text:#c9d1d9;--muted:#8b949e;--green:#3fb950;--red:#f85149}*{box-sizing:border-box}body{min-height:100vh;margin:0;display:grid;place-items:center;padding:20px;background:var(--bg);color:var(--text);font:14px/1.6 system-ui,sans-serif}.login{width:min(100%,360px);padding:30px;background:var(--panel);border:1px solid var(--line);border-radius:10px}.mark{width:42px;height:42px;margin-bottom:18px;display:grid;place-items:center;border:1px solid #2b5036;border-radius:10px;background:#182a20;color:var(--green)}h1{margin:0;font-size:20px;font-weight:600}.hint{margin:5px 0 22px;color:var(--muted);font-size:13px}label{display:block;margin-bottom:7px;color:var(--muted);font-size:12px}input{width:100%;height:44px;padding:9px 11px;border:1px solid var(--line);border-radius:6px;background:var(--bg);color:var(--text);font:16px system-ui,sans-serif}input:focus{outline:2px solid #58a6ff;outline-offset:1px}button{width:100%;height:42px;margin-top:16px;border:1px solid #2ea043;border-radius:6px;background:#238636;color:#fff;font:600 13px system-ui,sans-serif;cursor:pointer}button:hover{background:#2ea043}button:disabled{opacity:.6;cursor:wait}.error{margin:12px 0 0;color:var(--red);font-size:12px}@media(prefers-color-scheme:light){:root{color-scheme:light;--bg:#f6f8fa;--panel:#fff;--line:#d0d7de;--text:#24292f;--muted:#59636e;--green:#1a7f37;--red:#cf222e}.mark{background:#edf8ef;border-color:#91c99e}input{background:#fff;color:#24292f}}</style></head><body><form class="login" method="post" action="/login" novalidate><div class="mark" aria-hidden="true"><svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7"><path d="M12 3 4 6v6c0 5 8 9 8 9s8-4 8-9V6z"/><path d="m8 12 3 3 5-6"/></svg></div><h1>C3 AdBlock</h1><p class="hint">输入管理密码</p><label for="password">密码</label><input id="password" name="password" type="password" autocomplete="current-password" required autofocus><button type="submit">登录</button><p id="loginError" class="error" role="status" aria-live="polite" hidden></p></form><script>
(() => {
  'use strict';
  const key='c3-tab-session',form=document.querySelector('form'),password=document.getElementById('password');
  const button=form.querySelector('button'),error=document.getElementById('loginError');
  let busy=false;
  function show(text){error.textContent=text;error.hidden=!text;}
  function forget(){try{sessionStorage.removeItem(key);}catch(_){}}
  async function dashboard(token){
    const response=await fetch('/',{headers:{'X-C3-Session':token},cache:'no-store',signal:AbortSignal.timeout(7000)});
    if(!response.ok||response.headers.get('X-C3-Dashboard')!=='1'){forget();show('登录已失效，请重新输入密码。');return false;}
    const html=await response.text();document.open();document.write(html);document.close();return true;
  }
  form.addEventListener('submit',async event=>{
    event.preventDefault();if(busy)return;
    if(!password.value){show('请输入管理密码。');password.focus();return;}
    busy=true;button.disabled=true;show('');
    try{
      const body=new URLSearchParams({password:password.value});password.value='';
      const response=await fetch('/login',{method:'POST',body,cache:'no-store',signal:AbortSignal.timeout(7000)});
      const result=await response.json();
      if(!response.ok)throw Error(result.error||'登录失败，请重试。');
      if(!/^[a-f0-9]{32}$/.test(result.token))throw Error('登录响应无效，请重试。');
      try{sessionStorage.setItem(key,result.token);}catch(_){throw Error('浏览器无法使用会话存储，请允许此站点使用 sessionStorage。');}
      await dashboard(result.token);
    }catch(problem){show(problem.name==='TimeoutError'||problem.name==='AbortError'?'连接超时，请重试。':problem.message);}
    finally{busy=false;button.disabled=false;}
  });
  (async()=>{
    let token='';try{token=sessionStorage.getItem(key)||'';}catch(_){}
    if(!token)return;
    busy=true;button.disabled=true;
    try{await dashboard(token);}catch(_){show('恢复登录失败，请检查设备连接后刷新重试。');}
    finally{busy=false;button.disabled=false;}
  })();
})();
</script></body></html>)LOGIN";
