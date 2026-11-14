'use strict';
// Prototype only: API calls are handled by demo-api.js in this browser tab.
const batchState={clients:[],rules:[],clientSelected:new Set(),ruleSelected:new Set(),busy:false,checkEpoch:0};
const ui=id=>document.getElementById(id);
function batchMessage(id,text,state='info'){setFeedback(id,text,state);}
function matchesSearch(value,input){return value.toLowerCase().includes(input.value.trim().toLowerCase());}
function visibleClients(){return batchState.clients.filter(c=>[c.ip,c.mac,c.label||''].some(value=>matchesSearch(value,ui('clientSearch'))));}
function visibleRules(){return batchState.rules.filter(d=>matchesSearch(d,ui('ruleSearch')));}
function selectionControls(prefix,rows,selected,key,unit){
  ui(prefix+'BatchToolbar').hidden=selected.size===0;
  const count=rows.filter(row=>selected.has(key(row))).length;
  ui(prefix+'All').checked=rows.length>0&&count===rows.length;
  ui(prefix+'All').indeterminate=count>0&&count<rows.length;
  ui(prefix+'All').disabled=batchState.busy||rows.length===0;
  ui(prefix+'Selection').textContent=tr("已选 ")+selected.size+' '+unit+(selected.size>count?tr("（当前筛选外 ")+(selected.size-count)+' '+unit+'）':'');
  ui(prefix+'Clear').disabled=batchState.busy||selected.size===0;
}
function renderClientRows(){
  const rows=visibleClients();
  ui('ct').tBodies[0].innerHTML=rows.map(c=>{
    const white=!!c.whitelisted,action=c.banned?'unban':'ban',whiteAction=white?'unwhitelist':'whitelist';
    const accessTag=c.banned?tr("<span class=\"tag client-banned\">已禁用</span>"):white?tr("<span class=\"tag client-whitelisted\">白名单</span>"):'';
    return `<tr class="${batchState.clientSelected.has(c.ip)?'selected':''}"><td class=check-cell><input type=checkbox data-client="${esc(c.ip)}${tr("\" aria-label=\"选择客户端 ")}${esc(c.ip)}" ${batchState.clientSelected.has(c.ip)?'checked':''} ${batchState.busy?'disabled':''}></td><td>${c.label?`<span class=client-label title="${esc(c.label)}">${esc(c.label)}</span>`:""}<span class=client-identity>${esc(c.ip)}${accessTag}</span></td><td>${c.mac==='00:00:00:00:00:00'?tr("未知"):esc(c.mac)}</td><td class=b>${fmt(c.blocked)}</td><td class=a>${fmt(c.allowed)}</td><td><div class=client-row-actions><button class=icon-button data-client-label="${esc(c.ip)}" title="${tr('设置备注')}" aria-label="${tr('设置备注')}" ${batchState.busy?"disabled":""}>${iconMarkup("edit")}</button><button data-client-action="${action}" data-ip="${esc(c.ip)}" class="icon-button ${c.banned?'':'danger'}" title="${c.banned?tr("解除禁用"):tr("禁用设备")}" aria-label="${c.banned?tr("解除禁用"):tr("禁用设备")}" ${batchState.busy?'disabled':''}>${iconMarkup(c.banned?'allow':'ban')}</button><button data-client-action="${whiteAction}" data-ip="${esc(c.ip)}" class="icon-button ${white?'':'access-allow'}" title="${white?tr("移出白名单"):tr("加入白名单")}" aria-label="${white?tr("移出白名单"):tr("加入白名单")}" ${batchState.busy?'disabled':''}>${iconMarkup(white?'shieldRemove':'shieldAllow')}</button></div></td></tr>`;
  }).join('');
  ui('clientEmpty').hidden=rows.length>0;
  ui('clientEmpty').textContent=batchState.clients.length?tr("没有匹配的客户端。"):tr("暂无客户端请求");
  selectionControls('client',rows,batchState.clientSelected,c=>c.ip,tr("台"));
  ui('clientBan').disabled=batchState.busy||!batchState.clients.some(c=>batchState.clientSelected.has(c.ip)&&!c.banned);
  ui('clientUnban').disabled=batchState.busy||!batchState.clients.some(c=>batchState.clientSelected.has(c.ip)&&c.banned);
  ui('clientWhitelist').disabled=batchState.busy||!batchState.clients.some(c=>batchState.clientSelected.has(c.ip)&&!c.whitelisted);
  ui('clientUnwhitelist').disabled=batchState.busy||!batchState.clients.some(c=>batchState.clientSelected.has(c.ip)&&c.whitelisted);
  ui('clientResult').textContent=tr("显示 ")+rows.length+' / '+batchState.clients.length+tr(" 台 · 最多禁用 32 个 IP");
}
function renderRuleRows(){
  const rows=visibleRules();
  ui('cl').tBodies[0].innerHTML=rows.map(d=>`<tr class="${batchState.ruleSelected.has(d)?'selected':''}"><td class=check-cell><input type=checkbox data-rule="${esc(d)}${tr("\" aria-label=\"选择规则 ")}${esc(d)}" ${batchState.ruleSelected.has(d)?'checked':''} ${batchState.busy?'disabled':''}></td><td><span class="mono rule-text" title="${esc(d)}" tabindex=0>${esc(d)}</span></td><td style=text-align:right><button class="danger icon-button" data-rule-remove="${esc(d)}${tr("\" title=\"移除规则 ")}${esc(d)}${tr("\" aria-label=\"移除规则 ")}${esc(d)}" ${batchState.busy?'disabled':''}>${iconMarkup('remove')}</button></td></tr>`).join('');
  ui('ruleEmpty').hidden=rows.length>0;
  ui('ruleEmpty').textContent=batchState.rules.length?tr("没有匹配的自定义规则。"):tr("暂无自定义规则");
  selectionControls('rule',rows,batchState.ruleSelected,d=>d,tr("条"));
  ui('ruleRemove').disabled=batchState.busy||batchState.ruleSelected.size===0;
}
function renderBatchUI(s){
  batchState.clients=[...s.clients].sort((a,b)=>(b.blocked+b.allowed)-(a.blocked+a.allowed));
  batchState.rules=[...s.custom];
  for(const key of batchState.clientSelected)if(!batchState.clients.some(c=>c.ip===key))batchState.clientSelected.delete(key);
  for(const key of batchState.ruleSelected)if(!batchState.rules.includes(key))batchState.ruleSelected.delete(key);
  renderClientRows();renderRuleRows();
  ui('publicSummary').textContent=fmt(s.domains)+tr(" 条规则 · ")+(s.domains*5<1024?s.domains*5+' B':capacity(s.domains*5))+tr(" · 不保存域名明文。");
  // A load poll never imports the public names: no such API exists.
  if(batchState.listVersion!==undefined&&batchState.listVersion!==s.publicVersion){++batchState.checkEpoch;ui('checkButton').disabled=false;batchMessage('checkMessage',tr("公共名单已更新，请重新检测。"));}
  batchState.listVersion=s.publicVersion;
}
function batchControls(busy){
  batchState.busy=busy;renderClientRows();renderRuleRows();
  for(const id of ['addRule','bulkAdd','bulkToggle','bulkCancel','dom','bulkDomains','clientLabelSave','clientLabel','clientLabelCancel'])ui(id).disabled=busy;
}
async function batchAction(kind,action,items,messageId,done=()=>{}){
  if(batchState.busy)return;
  batchControls(true);
  batchMessage(messageId,tr("正在处理 ")+items.length+tr(" 项…"),'pending');
  try{
    const response=await api('/api/'+kind+'/batch',{method:'POST',headers:{...CSRF_HDRS,'X-Batch-Action':action,'Content-Type':'text/plain; charset=utf-8'},body:items.join('\n')});
    const message=await response.text();done();await load();
    batchMessage(messageId,message,'success');
  }catch(error){batchMessage(messageId,(feedbackUncertain(error)?tr("操作结果未确认，请重新连接后核对。"):tr("操作失败："))+feedbackError(error),'error');}
  finally{batchControls(false);}
}
function changeSelection(set,value,checked){if(checked)set.add(value);else set.delete(value);}
ui('clientSearch').addEventListener('input',renderClientRows);
ui('clientSearchPanel').addEventListener('submit',event=>{event.preventDefault();renderClientRows();});
ui('ruleSearchPanel').addEventListener('submit',event=>{event.preventDefault();renderRuleRows();});
function showClientSearch(open){
  ui('clientSearchPanel').hidden=!open;
  ui('clientSearchToggle').setAttribute('aria-expanded',String(open));
  setIconButton('clientSearchToggle',open?'close':'search',open?tr("收起客户端搜索"):tr("搜索客户端"));
  if(open)ui('clientSearch').focus();
  else{ui('clientSearch').value='';renderClientRows();ui('clientSearchToggle').focus();}
}
ui('clientSearchToggle').addEventListener('click',()=>showClientSearch(ui('clientSearchPanel').hidden));
ui('clientSearch').addEventListener('keydown',event=>{if(event.key==='Escape'){event.preventDefault();showClientSearch(false);}});
ui('ruleSearch').addEventListener('input',renderRuleRows);
function showRuleSearch(open){
  ui('ruleSearchPanel').hidden=!open;
  ui('ruleSearchToggle').setAttribute('aria-expanded',String(open));
  setIconButton('ruleSearchToggle',open?'close':'search',open?tr("收起搜索"):tr("搜索规则"));
  if(open)ui('ruleSearch').focus();
  else{ui('ruleSearch').value='';renderRuleRows();ui('ruleSearchToggle').focus();}
}
ui('ruleSearchToggle').addEventListener('click',()=>showRuleSearch(ui('ruleSearchPanel').hidden));
ui('ruleSearch').addEventListener('keydown',event=>{if(event.key==='Escape'){event.preventDefault();showRuleSearch(false);}});
ui('clientAll').addEventListener('change',e=>{for(const row of visibleClients())changeSelection(batchState.clientSelected,row.ip,e.target.checked);renderClientRows();});
ui('ruleAll').addEventListener('change',e=>{for(const rule of visibleRules())changeSelection(batchState.ruleSelected,rule,e.target.checked);renderRuleRows();});
for(const [prefix,set,render]of [['client',batchState.clientSelected,renderClientRows],['rule',batchState.ruleSelected,renderRuleRows]]){
  ui(prefix+'Clear').addEventListener('click',()=>{set.clear();render();});
}
ui('ct').addEventListener('change',e=>{if(e.target.dataset.client){changeSelection(batchState.clientSelected,e.target.dataset.client,e.target.checked);renderClientRows();}});
let editingClient='';
ui('ct').addEventListener('click',e=>{const button=e.target.closest('[data-client-label]');if(!button||button.disabled)return;const client=batchState.clients.find(c=>c.ip===button.dataset.clientLabel);if(!client)return;editingClient=client.ip;ui('clientLabelIdentity').textContent=client.ip;ui('clientLabel').value=client.label||'';ui('clientLabelForm').hidden=false;ui('clientLabel').focus();});
ui('clientLabelCancel').addEventListener('click',()=>{ui('clientLabelForm').hidden=true;editingClient='';});
ui('clientLabelForm').addEventListener('submit',async event=>{
  event.preventDefault();if(!editingClient||batchState.busy)return;batchControls(true);batchMessage('clientMessage',tr("正在保存备注…"),'pending');
  try{await api('/api/clients/label',{method:'POST',headers:{...CSRF_HDRS,'X-Client-IP':editingClient,'Content-Type':'application/json'},body:JSON.stringify({name:ui('clientLabel').value.trim()})});ui('clientLabelForm').hidden=true;editingClient='';await load();batchMessage('clientMessage',tr("备注已保存。"),'success');}
  catch(error){batchMessage('clientMessage',tr("备注保存失败：")+feedbackError(error),'error');}
  finally{batchControls(false);}
});
ui('ct').addEventListener('click',async e=>{const button=e.target.closest('[data-client-action]');if(button&&!button.disabled){const action=button.dataset.clientAction;if(action==='whitelist'&&!await PageDialog.confirm(tr("将此设备加入白名单？它的 DNS 查询仍经开发板解析，但会跳过禁用状态、自定义规则和公共名单过滤。"),{title:tr("加入白名单"),accept:tr("加入白名单")}))return;void batchAction('clients',action,[button.dataset.ip],'clientMessage');}});
ui('cl').addEventListener('change',e=>{if(e.target.dataset.rule){changeSelection(batchState.ruleSelected,e.target.dataset.rule,e.target.checked);renderRuleRows();}});
ui('cl').addEventListener('click',e=>{const button=e.target.closest('[data-rule-remove]');if(button&&!button.disabled)void batchAction('rules','remove',[button.dataset.ruleRemove],'ruleMessage',()=>batchState.ruleSelected.delete(button.dataset.ruleRemove));});
for(const action of ['ban','unban','whitelist','unwhitelist'])ui(({ban:'clientBan',unban:'clientUnban',whitelist:'clientWhitelist',unwhitelist:'clientUnwhitelist'})[action]).addEventListener('click',async()=>{
  const flag=action==='ban'||action==='unban'?'banned':'whitelisted',enable=action==='ban'||action==='whitelist';
  const items=batchState.clients.filter(c=>batchState.clientSelected.has(c.ip)&&!!c[flag]!==enable).map(c=>c.ip);
  if(!items.length)return;
  if(action==='ban'&&!await PageDialog.confirm(tr("禁用所选 ")+items.length+tr(" 台设备的 DNS 请求？关闭广告拦截时此禁用不执行。"),{title:tr("批量禁用设备"),accept:tr("禁用设备"),danger:true}))return;
  if(action==='whitelist'&&!await PageDialog.confirm(tr("将所选 ")+items.length+tr(" 台设备加入白名单？它们的 DNS 查询仍经开发板解析，但会跳过禁用状态、自定义规则和公共名单过滤。"),{title:tr("批量加入白名单"),accept:tr("加入白名单")}))return;
  void batchAction('clients',action,items,'clientMessage',()=>batchState.clientSelected.clear());
});
ui('ruleRemove').addEventListener('click',async()=>{const items=[...batchState.ruleSelected];if(items.length&&await PageDialog.confirm(tr("删除所选 ")+items.length+tr(" 条自定义规则？"),{title:tr("删除自定义规则"),accept:tr("删除所选"),danger:true}))void batchAction('rules','remove',items,'ruleMessage',()=>batchState.ruleSelected.clear());});
function showBulkEditor(open){ui('bulkEditor').hidden=!open;ui('bulkToggle').setAttribute('aria-expanded',String(open));if(open)ui('bulkDomains').focus();}
ui('bulkToggle').addEventListener('click',()=>showBulkEditor(ui('bulkEditor').hidden));
ui('bulkCancel').addEventListener('click',()=>showBulkEditor(false));
ui('bulkAdd').addEventListener('click',()=>{
  const items=ui('bulkDomains').value.split(/\r?\n/).map(d=>d.trim()).filter(Boolean);
  if(!items.length){batchMessage('ruleMessage',tr("请先填写域名，每行一条。"),true);return;}
  void batchAction('rules','add',items,'ruleMessage',()=>{ui('bulkDomains').value='';showBulkEditor(false);});
});
ui('demoReset')?.addEventListener('click',()=>{window.DemoAPI.reset();location.reload();});
ui('checkButton').addEventListener('click',async()=>{
  const domain=ui('checkDomain').value.trim();if(!domain){batchMessage('checkMessage',tr("请先填写要检测的完整域名。"),'error');ui('checkDomain').focus();return;}
  const epoch=++batchState.checkEpoch;ui('checkButton').disabled=true;batchMessage('checkMessage',tr("正在检测公共名单哈希…"),'pending');
  try{
    const result=await(await api('/api/blocklist/check?d='+encodeURIComponent(domain))).json();
    if(epoch!==batchState.checkEpoch)return;
    batchMessage('checkMessage',result.domain+'：'+(result.matched?tr("命中公共名单，匹配候选规则 ")+result.rule:tr("未命中公共名单"))+'。'+(blockstate.dataset.on==='0'?tr("当前拦截已关闭；这里只报告名单匹配。"):''),'success');
  }catch(error){if(epoch===batchState.checkEpoch)batchMessage('checkMessage',tr("检测失败：")+feedbackError(error),'error');}
  finally{if(epoch===batchState.checkEpoch)ui('checkButton').disabled=false;}
});
ui('checkDomain').addEventListener('input',()=>{++batchState.checkEpoch;ui('checkButton').disabled=false;batchMessage('checkMessage',tr("点击检测按钮查询，不会自动发送逐字搜索请求。"));});
ui('checkDomain').addEventListener('keydown',e=>{if(e.key==='Enter'){e.preventDefault();ui('checkButton').click();}});
ui('exportBin').addEventListener('click',async()=>{
  if(listBusy)return;ui('exportBin').disabled=true;
  const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),30000);
  setFeedback('upmsg',tr("正在读取 BIN 名单…"),'pending');
  try{
    const response=await fetch('/blocklist',{headers:CSRF_HDRS,cache:'no-store',signal:controller.signal});
    if(!response.ok)throw Error(response.status===404?tr("公共名单为空，暂无可导出的 BIN。"):await response.text()||'HTTP '+response.status);
    const blob=await response.blob();if(!blob.size)throw Error(tr("公共名单为空，暂无可导出的 BIN。"));
    const url=URL.createObjectURL(blob);
    const link=document.createElement('a');link.href=url;link.download='blocklist.bin';link.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
    setFeedback('upmsg',tr("已发起 BIN 下载，请在浏览器中查看下载结果。"),'success');
  }catch(error){setFeedback('upmsg',tr("导出失败：")+feedbackError(error),'error');}
  finally{clearTimeout(timer);ui('exportBin').disabled=false;}
});
