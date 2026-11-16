/* Network changes are explicit, revision checked and confirmed after reconnect. */
(() => {
  'use strict';
  const el=id=>document.getElementById(id),form=el('networkForm'),mode=el('networkMode'),hostname=el('networkHostname');
  const inputs=['networkIp','networkMask','networkGateway','networkDns1','networkDns2'].map(el);
  let saved=null,dirty=false,busy=false,pending=false;
  function toggle(){el('networkFields').hidden=mode.value!=='static';}
  function controls(){
    for(const control of form.querySelectorAll('input,select,button'))control.disabled=busy||pending||!saved?.available;
    el('networkReload').disabled=busy;
    el('networkConfirm').disabled=busy||!pending;
  }
  function address(value){
    if(!/^\d{1,3}(\.\d{1,3}){3}$/.test(value))return null;
    const parts=value.split('.').map(Number);
    return parts.some(n=>n>255)?null:parts.reduce((n,x)=>(n*256+x)>>>0,0);
  }
  function unicast(ip){const first=ip>>>24;return first>0&&first<224&&first!==127&&(ip>>>16)!==0xa9fe;}
  function validate(){
    if(!/^[a-z][a-z0-9-]{0,30}$/.test(hostname.value.trim())||hostname.value.trim().endsWith('-'))return tr("主机名须为 1–31 位小写字母、数字或短横线，以字母开头，不能以短横线结尾；不含 .local。");
    if(mode.value==='dhcp')return null;
    const values=inputs.map(input=>input.value.trim()),parsed=values.map((value,i)=>i===4&&!value?0:address(value));
    const [ip,mask,gateway,dns1,dns2]=parsed;
    if(parsed.some(v=>v===null))return tr("请填写有效的 IPv4 地址，备用 DNS 可留空。");
    const host=(~mask)>>>0;
    if(!mask||host<3||(host&((host+1)>>>0)))return tr("子网掩码须连续，范围为 /1 至 /30。");
    if(!unicast(ip)||!unicast(gateway)||ip===gateway||(ip&mask)!==(gateway&mask)||!(ip&host)||(ip&host)===host||!(gateway&host)||(gateway&host)===host)return tr("IP 和网关须为同一子网内不同的可用主机地址。");
    if(!unicast(dns1)||(dns2&&!unicast(dns2))||dns1===ip||dns2===ip)return tr("DNS 须为有效的服务器地址，不能填写设备自身 IP。");
    return null;
  }
  function errorText(error){
    const value=String(error.message||error);
    if(value.includes('network_conflict'))return tr("设置已被其他页面修改，或正在等待确认。请重新载入后再试。");
    if(value.includes('network_save_failed'))return tr("保存失败，原网络设置保留。请重试。");
    if(value.includes('invalid_network_settings'))return tr("网络参数无效，请检查 IP、掩码、网关和 DNS。");
    return value;
  }
  async function refresh(force=false){
    if(busy)return;
    try{
      const value=await(await api('/api/network',{headers:CSRF_HDRS})).json();
      pending=value.pending;el('networkPending').hidden=!pending;
      el('networkPendingText').textContent=pending?tr("新网络设置待确认，剩余 ")+value.confirmSeconds+tr(" 秒；超时将自动恢复原设置并重启。"):'';
      el('networkCurrent').textContent=tr("当前地址：")+value.currentIp+' · '+tr("网关：")+value.currentGateway;
      const link=el('networkHostLink');link.href='http://'+value.hostname+'.local/';link.textContent=link.href;
      if(!dirty||force||pending){
        saved=value;dirty=false;mode.value=value.mode;hostname.value=value.hostname;
        const names=value.mode==='static'?['ip','mask','gateway','dns1','dns2']:['currentIp','currentMask','currentGateway','currentDns1','currentDns2'];
        inputs.forEach((input,i)=>input.value=value[names[i]]==='0.0.0.0'?'':value[names[i]]||'');toggle();
      }
      if(!value.available)setFeedback('networkMessage',tr("网络配置无法读取，请先保留现状；需要恢复时可清除 Wi-Fi 重新配网。"),'error');
      controls();
    }catch(error){setFeedback('networkMessage',tr("读取网络设置失败：")+errorText(error),'error');}
  }
  form.addEventListener('input',()=>{dirty=true;toggle();});
  mode.addEventListener('change',()=>{dirty=true;toggle();});
  el('networkReload').addEventListener('click',async()=>{
    if(dirty&&!await PageDialog.confirm(tr("重新载入会丢弃未保存的网络设置。继续？")))return;
    await refresh(true);
  });
  form.addEventListener('submit',async event=>{
    event.preventDefault();if(busy||pending||!saved?.available)return;
    const problem=validate();if(problem){setFeedback('networkMessage',problem,'error');return;}
    const fixed=mode.value==='static',values=inputs.map(input=>input.value.trim());
    const target=fixed?values[0]:saved.currentIp;
    const prompt=tr("保存后设备将重启，当前连接会断开。请在新地址登录并于两分钟内确认，否则自动恢复原设置。")+
      (target?' '+tr("新地址：")+'http://'+target+'/':tr("自动获取模式请从路由器查看新 IP。"));
    if(!await PageDialog.confirm(prompt,{title:tr("更改网络设置"),accept:tr("保存并重启")}))return;
    if(window.DataCard?.hasDraft()&&!await PageDialog.confirm(tr("重启将丢弃接口中未保存的草稿。继续？"),{danger:true}))return;
    busy=true;controls();setFeedback('networkMessage',tr("正在保存网络设置…"),'pending');
    try{
      const body=[saved.revision,mode.value,...(fixed?values:['','','','','']),hostname.value.trim()].join('\n');
      const result=await(await api('/api/network',{method:'PUT',headers:{...CSRF_HDRS,'Content-Type':'text/plain'},body})).json();
      if(!result.changed){setFeedback('networkMessage',tr("网络设置未变化，无需重启。"),'success');return;}
      dirty=false;pending=true;setFeedback('networkMessage',tr("设置已保存，设备正在重启。请在新地址重新登录并确认保留。"),'success');
      if(target){const link=document.createElement('a');link.href='http://'+target+'/';link.textContent=link.href;link.target='_blank';link.rel='noopener';el('networkMessage').append(' ',link);}
      const hostLink=document.createElement('a');hostLink.href='http://'+hostname.value.trim()+'.local/';hostLink.textContent=hostLink.href;hostLink.target='_blank';hostLink.rel='noopener';el('networkMessage').append(' ',hostLink);
      if(location.protocol==='file:')await refreshPreview();
    }catch(error){setFeedback('networkMessage',tr("保存失败或结果未确认：")+errorText(error),'error');}
    finally{busy=false;controls();}
  });
  async function refreshPreview(){busy=false;await refresh(true);}
  el('networkConfirm').addEventListener('click',async()=>{
    if(busy||!pending||!saved)return;busy=true;controls();
    try{
      await api('/api/network/confirm',{method:'POST',headers:{...CSRF_HDRS,'Content-Type':'text/plain'},body:String(saved.revision)});
      pending=false;el('networkPending').hidden=true;setFeedback('networkMessage',tr("新网络设置已确认，重启后继续生效。"),'success');
      busy=false;await refresh(true);
    }catch(error){setFeedback('networkMessage',tr("确认失败：")+errorText(error),'error');}
    finally{busy=false;controls();}
  });
  refresh();setInterval(()=>{if(pending&&!document.hidden)refresh();},3000);
})();
