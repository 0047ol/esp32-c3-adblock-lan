/* Independent JSON endpoints; standalone browser simulation only. */
(() => {
  'use strict';
  const byId=id=>document.getElementById(id),editor=byId('editor');
  const saveButton=byId('save'),reloadButton=byId('reload'),formatButton=byId('format'),compressButton=byId('compress');
  let items=[],selected=null,host='',lanHostname='',baseTag='',remoteTag='',dirty=false,saving=false,mutating=false,loaded=false,epoch=0;
  let polling=false,pollSerial=0,listSerial=0;
  let renameId=null;
  let endpointLimit=0,maxBytes=0;
  const pendingItems=new Set();
  let sourceId=null,sourceDirty=false,sourceMode='manual';
  let jsonFeedbackLocked=false;
  const contentUrl=id=>'/api/datasets/'+encodeURIComponent(id)+'/content';
  const address=path=>host?'http://'+host+path:path;
  const modeOf=item=>item?.source?.mode||(item?.source?.url?'remote':'manual');
  const modeName=mode=>({manual:tr("手动编辑"),remote:tr("远程拉取"),post:tr("POST 上报")})[mode];
  function applyMetadata(item){
    items=items.map(previous=>previous.id===item.id?item:previous);
    if(selected?.id===item.id)selected=item;
  }
  function status(text,state='info'){if(!jsonFeedbackLocked)setFeedback('jsonStatus',text,state);}
  function result(text,state){jsonFeedbackLocked=true;setFeedback('jsonStatus',text,state);}
  function message(text,state='info',placement='catalog'){
    const target=byId('datasetMessage');
    if(placement==='source')byId('datasetSourceFeedback').append(target);
    else byId('datasetCreateForm').after(target);
    setFeedback('datasetMessage',text,state);
  }
  function sourceMessage(text,state='info'){message(text,state,'source');}
  function controls(){
    const busy=saving||mutating||pendingItems.has(selected?.id),remote=sourceMode!=='manual';
    const writable=sourceMode==='manual'&&modeOf(selected)==='manual';
    byId('datasetManualPanel').hidden=remote;
    saveButton.disabled=!loaded||!dirty||busy||!writable||remoteTag!==baseTag;
    reloadButton.disabled=!selected||busy||!writable;formatButton.disabled=compressButton.disabled=!loaded||busy||!writable;editor.readOnly=busy||!writable;
    byId('jsonBytes').textContent=new TextEncoder().encode(editor.value).length+' / '+(maxBytes||'—')+tr(" 字节")+(dirty?tr(" · 未保存"):'');
    byId('datasetCreateToggle').disabled=busy||(byId('datasetCreateForm').hidden&&(!endpointLimit||items.length>=endpointLimit));
    byId('datasetCreateSubmit').disabled=busy||(!renameId&&(!endpointLimit||items.length>=endpointLimit));
    byId('datasetRename').disabled=busy||!selected;
    byId('datasetCreateCancel').disabled=busy;
    for(const button of byId('datasetList').querySelectorAll('button')){
      const id=button.closest('[data-dataset]').dataset.dataset;
      button.disabled=mutating||pendingItems.has(id)||(saving&&(id===selected?.id||button.hasAttribute('data-dataset-select')));
    }
    for(const row of byId('datasetList').querySelectorAll('[data-dataset]'))row.setAttribute('aria-busy',String(pendingItems.has(row.dataset.dataset)));
    for(const control of byId('datasetDetails').querySelectorAll('.dataset-source input,.dataset-source button'))control.disabled=!selected||busy;
  }
  function renderSource(){
    if(!selected)return;
    const source=selected.source||{url:'',seconds:86400,status:tr("尚未更新")};
    sourceMode=modeOf(selected);
    if(sourceId!==selected.id||!sourceDirty){
      sourceId=selected.id;sourceDirty=false;sourceMode=source.mode||(source.url?'remote':'manual');
      byId('datasetRemoteUrl').value=source.url;
      byId('datasetRemoteHours').value=Math.floor(source.seconds/3600);
      byId('datasetRemoteMinutes').value=Math.floor(source.seconds%3600/60);
      byId('datasetRemoteSeconds').value=source.seconds%60;
      byId('datasetPostKey').value='';
      byId('datasetPostKey').placeholder=source.keyConfigured?tr("已配置；留空保留当前密钥"):tr("至少 16 位");
    }
    byId('datasetManual').checked=sourceMode==='manual';byId('datasetRemote').checked=sourceMode==='remote';byId('datasetPost').checked=sourceMode==='post';
    byId('datasetRemoteForm').hidden=sourceMode!=='remote';
    byId('datasetPostForm').hidden=sourceMode!=='post';
    const postUrl=address('/data/'+selected.path.split('/').pop()+'/report');byId('datasetPostUrl').textContent=postUrl;byId('datasetPostUrl').href=postUrl;
    const button=byId('datasetSourceSave');button.hidden=sourceMode==='manual';
    button.textContent=sourceMode==='remote'&&selected.enabled?tr("保存并更新"):tr("保存设置");
    byId('datasetSourceHint').textContent=sourceMode==='remote'?tr("定时拉取远程 JSON 并替换当前接口整份内容，失败保留旧数据。")+(!selected.enabled?tr(" 接口停用期间暂停拉取。"):''):
      sourceMode==='post'?tr("正文须先准备为电脑目录数组（可用 []）；上报按 ID 替换或追加完整记录，保留其他电脑；合并后最多 ")+(maxBytes/1024)+' KiB。'+(!selected.enabled?tr(" 接口停用期间拒绝上报。"):''):
      tr("切换模式确认后立即生效，已有数据保留；各接口独立设置。");
    const remoteStatus=byId('datasetRemoteStatus');remoteStatus.hidden=sourceMode==='manual';
    remoteStatus.textContent=sourceMode==='post'?(source.keyConfigured?tr("POST 上报已启用"):tr("请设置至少 16 位密钥"))+(!selected.enabled?tr(" · 接口停用"):''):source.url?I18n.server(source.status||tr("尚未更新"))+(!selected.enabled?tr(" · 定时拉取已暂停"):''):'';
    remoteStatus.dataset.error=String(Boolean(source.error));
  }
  function renderHeader(){
    byId('datasetEmpty').hidden=Boolean(selected);byId('datasetDetails').hidden=!selected;
    if(!selected)return;
    byId('datasetEditorName').textContent=selected.name;
    byId('datasetEditorState').textContent=selected.enabled?tr("已启用"):tr("已停用");
    byId('datasetEditorState').dataset.enabled=String(selected.enabled);
    byId('dataJsonUrl').textContent=address(selected.path);
    byId('dataJsonUrl').href=address(selected.path);
    const localLink=byId('dataLocalUrl');localLink.hidden=!lanHostname;
    localLink.href='http://'+lanHostname+'.local'+selected.path;localLink.textContent=localLink.href;
    localLink.title=tr("主机名生效取决于客户端和局域网是否支持 mDNS。");
    renderSource();
  }
  function renderList(){
    byId('datasetCount').textContent=items.length+' / '+(endpointLimit||'—')+tr(" 个接口");
    byId('datasetList').innerHTML=items.map(item=>`<li class="dataset-item ${item.id===selected?.id?'is-selected':''}" data-dataset="${esc(item.id)}"><button type=button class=dataset-select data-dataset-select="${esc(item.id)}" aria-pressed="${item.id===selected?.id}${tr("\" title=\"编辑 ")}${esc(item.name)}${tr(" 的数据\"><strong>")}${esc(item.name)}</strong><code title="${esc(item.path)}">（${esc(item.path)}）</code></button><div class=dataset-item-footer><span class=dataset-state data-enabled="${item.enabled}">${item.enabled?tr("已启用"):tr("已停用")}</span><span class=dataset-size>${item.bytes} B</span><div class=dataset-actions><button type=button class="icon-button ${item.enabled?'danger':'dataset-enable'}" data-dataset-toggle="${esc(item.id)}" title="${item.enabled?tr("停用"):tr("启用")}${tr("接口：")}${esc(item.name)}" aria-label="${item.enabled?tr("停用"):tr("启用")}${tr("接口：")}${esc(item.name)}">${iconMarkup('power')}</button><button type=button class="icon-button danger" data-dataset-delete="${esc(item.id)}${tr("\" title=\"删除接口：")}${esc(item.name)}${tr("\" aria-label=\"删除接口：")}${esc(item.name)}">${iconMarkup('remove')}</button></div></div></li>`).join('')||tr("<li class=dataset-list-empty>尚未创建接口</li>");
    renderHeader();controls();
  }
  function render(raw,tag){
    JSON.parse(raw);editor.value=raw;baseTag=remoteTag=tag;dirty=false;loaded=true;editor.disabled=false;
    if(selected){
      items=items.map(item=>item.id===selected.id?{...item,etag:tag,bytes:new TextEncoder().encode(raw).length}:item);
      selected=items.find(item=>item.id===selected.id)||selected;
    }
    byId('jsonMeta').textContent=tr("最近同步：")+new Date().toLocaleTimeString(I18n.locale(),{hour12:false})+tr(" · 版本 ")+tag.replaceAll('"','');
    renderList();
  }
  async function request(url,options={}){
    const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),7000),headers=new Headers(options.headers||{});
    headers.set('X-Requested-With','c3-adblock');
    try{
      const response=await fetch(url,{...options,headers,cache:'no-store',signal:controller.signal}),body=await response.text();
      return {status:response.status,ok:response.ok,headers:response.headers,text:async()=>body};
    }finally{clearTimeout(timer);}
  }
  async function canLeave(){return (!dirty&&!sourceDirty)||await PageDialog.confirm(tr("切换接口会丢弃当前未保存的修改，继续吗？"),{title:tr("放弃未保存的修改"),accept:tr("放弃并继续"),danger:true});}
  async function select(id,discard=false){
    if(selected?.id===id&&selected){(sourceMode==='remote'?byId('datasetRemoteUrl'):sourceMode==='post'?byId('datasetPostKey'):editor).focus();return true;}
    if(saving||(!discard&&(mutating||!await canLeave())))return false;
    selected=items.find(item=>item.id===id)||null;
    ++epoch;++pollSerial;polling=false;baseTag=remoteTag='';dirty=false;loaded=false;sourceDirty=false;sourceId=null;jsonFeedbackLocked=false;
    editor.value='';editor.disabled=true;byId('jsonMeta').textContent='';renderList();
    if(selected){status(tr("正在载入 ")+selected.name+'…');await poll();}
    return true;
  }
  async function refreshList(preferredId=null){
    const serial=++listSerial;
    try{
      const response=await request('/api/datasets');
      if(!response.ok)throw Error('HTTP '+response.status);
      const result=JSON.parse(await response.text());if(serial!==listSerial)return;
      if(!Number.isInteger(result.limit)||result.limit<1)throw Error(tr("接口数量上限无效"));
      if(!Number.isInteger(result.maxBytes)||result.maxBytes<1)throw Error(tr("接口内容上限无效"));
      endpointLimit=result.limit;maxBytes=result.maxBytes;byId('datasetCapacity').textContent=tr("每个最大 ")+(maxBytes/1024)+' KiB';items=result.items;
      if(preferredId){await select(preferredId,true);return;}
      const current=items.find(item=>item.id===selected?.id);
      if(current){selected=current;renderList();}
      else if(dirty||sourceDirty){loaded=false;const text=tr("当前接口已删除，草稿已保留。请复制草稿后切换接口。");status(text,true);message(text,true);renderList();}
      else await select(items[0]?.id||null,true);
    }catch(error){message(tr("接口列表读取失败：")+error.message,true);}
  }
  function draftStatus(){status(remoteTag!==baseTag?tr("数据已被其他客户端更新。请先复制草稿，再载入最新数据。"):tr("有未保存的修改，自动刷新不会覆盖草稿。"),remoteTag!==baseTag);}
  async function poll(){
    if(polling||saving||mutating||!selected||pendingItems.has(selected.id)||sourceMode!=='manual'||modeOf(selected)!=='manual')return;
    polling=true;const startedAt=epoch,serial=++pollSerial,id=selected.id;
    try{
      const response=await request(contentUrl(id),{headers:remoteTag?{'If-None-Match':remoteTag}:{}});
      if(startedAt!==epoch||saving||mutating||pendingItems.has(id))return;
      if(response.status===404){loaded=false;controls();await refreshList();return;}
      if(response.status===304){if(dirty)draftStatus();else status(tr("已连接，数据为最新版本。"));return;}
      if(!response.ok)throw Error('HTTP '+response.status);
      const raw=await response.text(),tag=response.headers.get('ETag');
      if(startedAt!==epoch||saving||mutating||pendingItems.has(id))return;
      if(!tag)throw Error(tr("未返回版本信息"));JSON.parse(raw);remoteTag=tag;
      if(dirty){if(remoteTag!==baseTag)jsonFeedbackLocked=false;controls();draftStatus();return;}
      if(tag!==baseTag)jsonFeedbackLocked=false;
      render(raw,tag);status(tr("已同步；未编辑时每 2 秒自动刷新。"));
    }catch(error){if(startedAt===epoch&&!saving&&!mutating)status(tr("同步失败，将自动重试：")+error.message,true);}
    finally{if(serial===pollSerial)polling=false;}
  }
  function showCreate(open,item=null){
    renameId=open&&item?item.id:null;
    byId('datasetCreateForm').hidden=!open;byId('datasetCreateToggle').setAttribute('aria-expanded',String(open));
    setIconButton('datasetCreateToggle',open?'close':'plus',open?tr("收起接口表单"):tr("新建接口"));
    byId('datasetSlug').disabled=false;
    byId('datasetCreateSubmit').textContent=renameId?tr("保存更改"):tr("创建接口");
    if(item){byId('datasetName').value=item.name;byId('datasetSlug').value=item.path.slice(6);}
    if(open)byId('datasetName').focus();else byId('datasetCreateForm').reset();
    controls();
  }
  byId('datasetRename').addEventListener('click',()=>{if(selected&&!saving&&!mutating)showCreate(true,selected);});
  byId('datasetCreateToggle').addEventListener('click',()=>showCreate(byId('datasetCreateForm').hidden));
  byId('datasetCreateCancel').addEventListener('click',()=>showCreate(false));
  byId('datasetCreateForm').addEventListener('submit',async event=>{
    event.preventDefault();if(saving||mutating||(!renameId&&!await canLeave()))return;
    const current=items.find(item=>item.id===renameId),slug=byId('datasetSlug').value.trim();
    if(current&&current.path!=='/data/'+slug&&!await PageDialog.confirm(tr("接口地址将由 ")+address(current.path)+tr(" 改为 ")+address('/data/'+slug)+tr("。旧地址将返回 404，请同步修改读取端配置。继续保存？"),{title:tr("修改接口地址"),accept:tr("保存更改")}))return;
    mutating=true;++epoch;++listSerial;controls();message(renameId?tr("正在保存接口…"):tr("正在创建接口…"),'pending');let created;
    try{
      const renaming=items.find(item=>item.id===renameId);
      if(renameId&&!renaming)throw Error(tr("接口已删除，请刷新列表。"));
      const response=await request('/api/datasets'+(renaming?'/'+renaming.id:''),{method:renaming?'PATCH':'POST',headers:{'Content-Type':'application/json',...(renaming?{'If-Match':renaming.etag}:{})},body:JSON.stringify({name:byId('datasetName').value.trim(),slug})});
      if(!response.ok)throw Error(await response.text());
      const result=JSON.parse(await response.text());if(!renaming)created=result;
      showCreate(false);message(renaming?tr("接口已更新，数据和草稿保留；请使用列表中的最新地址。"):tr("接口已创建，填写 JSON 后保存即可。"),'success');
    }catch(error){message((feedbackUncertain(error)?tr("提交结果未确认，请重新连接后核对接口列表。"):renameId?tr("修改失败："):tr("创建失败："))+feedbackError(error),'error');}
    finally{mutating=false;controls();}
    await refreshList(created?created.id:null);
  });
  byId('datasetList').addEventListener('click',async event=>{
    const button=event.target.closest('button');if(!button||button.disabled||mutating)return;
    const id=button.dataset.datasetSelect||button.dataset.datasetToggle||button.dataset.datasetDelete;
    const item=items.find(item=>item.id===id);if(!item)return;
    if(pendingItems.has(id)||(saving&&selected?.id===id))return;
    if(button.hasAttribute('data-dataset-select')){await select(id);return;}
    const removing=button.hasAttribute('data-dataset-delete');
    if(removing&&!await PageDialog.confirm(tr("删除接口“")+item.name+tr("”及其已保存数据？")+(selected?.id===id&&dirty?tr("当前未保存的修改也会丢弃。"):'')+tr("此操作无法撤销。"),{title:tr("删除接口"),accept:tr("删除接口"),danger:true}))return;
    if(!removing&&item.enabled&&!await PageDialog.confirm(tr("停用接口“")+item.name+tr("”？公开读取将返回 404，数据会保留。"),{title:tr("停用接口"),accept:tr("停用接口"),danger:true}))return;
    pendingItems.add(id);if(selected?.id===id)++epoch;++listSerial;controls();
    message(tr("正在")+(removing?tr("删除"):item.enabled?tr("停用"):tr("启用"))+'“'+item.name+'”…','pending');
    try{
      const response=await request('/api/datasets/'+encodeURIComponent(id),{method:removing?'DELETE':'PATCH',headers:{'Content-Type':'application/json','If-Match':item.etag},...(!removing?{body:JSON.stringify({enabled:!item.enabled})}:{})});
      if(!response.ok)throw Error(await response.text());
      if(removing&&selected?.id===id){dirty=false;selected=null;loaded=false;editor.value='';++pollSerial;polling=false;}
      message('“'+item.name+'”'+(removing?tr("接口已删除。"):item.enabled?tr("接口已停用，数据保留，远程拉取暂停。"):tr("接口已启用。")),'success');
    }catch(error){message((feedbackUncertain(error)?tr("操作结果未确认，请重新连接后核对接口状态。"):tr("操作失败："))+feedbackError(error),'error');}
    finally{pendingItems.delete(id);controls();}
    await refreshList();
  });
  async function switchMode(nextMode){
    if(!selected||saving||mutating||pendingItems.has(selected.id))return;
    const item=selected,id=item.id,previousMode=modeOf(item);
    // The checked tab represents committed state, including during confirmation.
    sourceMode=previousMode;renderSource();
    if(nextMode===previousMode)return;
    let attempted=false;mutating=true;controls();
    try{
      const source=item.source||{},fields=[];
      let url=byId('datasetRemoteUrl').value.trim()||source.url||'';
      let key=byId('datasetPostKey').value;
      if(nextMode==='remote')fields.push({name:'url',label:tr("远程 JSON 地址"),value:url,maxLength:1024});
      if(nextMode==='post'&&(!source.keyConfigured||key))fields.push({name:'key',label:tr("POST 上报密钥（16–128 位）"),type:'password',value:key,maxLength:128});
      const answer=await PageDialog.confirm(tr("将“")+item.name+tr("”从")+modeName(previousMode)+tr("切换为")+modeName(nextMode)+tr("？确认后立即生效，已有数据保留。")+
        (nextMode==='remote'&&item.enabled?tr("将立即拉取一次远程数据，成功后替换本接口内容。"):'')+
        (nextMode==='post'?tr("外部程序将按 ID 更新电脑目录，请确保现有正文是电脑目录数组。"):'')+
        (dirty?tr("未保存的 JSON 草稿会保留，返回手动编辑时请核对数据版本。"):''),{
        title:tr("切换数据来源"),accept:tr("确认切换"),fields,
        validate(values){
          if(nextMode==='remote'){
            try{const parsed=new URL(values.url.trim());if(!['http:','https:'].includes(parsed.protocol)||/\s/.test(values.url.trim())||values.url.trim().length>1024)throw Error();}
            catch(_){return tr("请填写有效 HTTP / HTTPS 地址。");}
          }
          if(nextMode==='post'&&fields.some(field=>field.name==='key')&&!/^[\x21-\x7e]{16,128}$/.test(values.key))return tr("密钥须为 16–128 位可打印 ASCII 字符，不能含空格。");
        }
      });
      if(!answer)return;
      attempted=true;
      if(nextMode==='remote')url=answer.url.trim();
      if(answer.key)key=answer.key;
      pendingItems.add(id);++epoch;++listSerial;++pollSerial;polling=false;
      sourceMessage(tr("正在切换为")+modeName(nextMode)+'…','pending');
      // POST and remote updates can change the content ETag between catalog
      // polls. Recheck just before committing; a concurrent mode change needs
      // a new confirmation rather than silently overriding another manager.
      const listing=await request('/api/datasets');
      if(!listing.ok)throw Error('HTTP '+listing.status);
      const latest=JSON.parse(await listing.text()).items.find(entry=>entry.id===id);
      if(!latest)throw Error(tr("接口已删除，请刷新列表。"));
      if(modeOf(latest)!==previousMode)throw Error(tr("接口模式已被其他客户端修改，请核对后重新切换。"));
      const payload={mode:nextMode,url:nextMode==='remote'?url:'',seconds:source.seconds||86400};
      if(key&&nextMode==='post')payload.key=key;
      const response=await request('/api/datasets/'+encodeURIComponent(id)+'/source',{method:'PUT',headers:{'Content-Type':'application/json','If-Match':latest.etag},body:JSON.stringify(payload)});
      if(!response.ok)throw Error('HTTP '+response.status+' '+await response.text());
      applyMetadata(JSON.parse(await response.text()));sourceDirty=false;sourceMode=nextMode;sourceId=id;renderList();
      if(nextMode==='remote'&&item.enabled){
        const update=await request('/api/datasets/'+encodeURIComponent(id)+'/refresh',{method:'POST',headers:{'If-Match':selected.etag}});
        if(!update.ok){sourceMessage(tr("已切换为远程拉取；本次更新失败，原数据和草稿保留：")+await update.text(),'error');return;}
        applyMetadata(JSON.parse(await update.text()));
      }
      sourceMessage(tr("已切换为")+modeName(nextMode)+(nextMode==='remote'&&item.enabled?tr("，数据已更新。"):tr("，已有数据保留。")),'success');
    }catch(error){sourceMessage((feedbackUncertain(error)?tr("切换结果未确认，正在核对设备当前模式；草稿保留。"):tr("切换失败，原模式和草稿保留："))+' '+feedbackError(error),'error');}
    finally{
      if(attempted)sourceDirty=false;
      pendingItems.delete(id);mutating=false;controls();await refreshList();if(selected?.id===id)await poll();
    }
  }
  for(const input of byId('datasetDetails').querySelectorAll('.dataset-source input')){
    if(input.name==='datasetSource')input.addEventListener('change',()=>switchMode(input.value));
    else input.addEventListener('input',()=>{sourceDirty=true;renderSource();controls();});
  }
  byId('datasetRemoteForm').addEventListener('submit',event=>{event.preventDefault();byId('datasetSourceSave').click();});
  byId('datasetPostForm').addEventListener('submit',event=>{event.preventDefault();byId('datasetSourceSave').click();});
  byId('datasetSourceSave').addEventListener('click',async()=>{
    if(!selected||saving||mutating||pendingItems.has(selected.id))return;
    const item=selected,id=item.id,mode=sourceMode,url=mode==='remote'?byId('datasetRemoteUrl').value.trim():'';
    const key=mode==='post'?byId('datasetPostKey').value.trim():'';
    let seconds=item.source?.seconds||86400;
    if(mode==='remote'){
      try{
        const parsed=new URL(url);
        if(!['http:','https:'].includes(parsed.protocol)||/\s/.test(url)||url.length>1024)throw Error(tr("请填写有效 HTTP / HTTPS 地址"));
        const values=['Hours','Minutes','Seconds'].map(unit=>byId('datasetRemote'+unit).value);
        if(values.some(value=>!/^\d+$/.test(value)))throw Error(tr("时分秒须为非负整数"));
        const [h,m,s]=values.map(Number);seconds=h*3600+m*60+s;
        if(h>720||m>59||s>59||seconds<1||seconds>2592000)throw Error(tr("更新间隔为 1 秒至 720 小时"));
      }catch(error){sourceMessage(tr("无法保存：")+feedbackError(error),'error');return;}
      if(!await PageDialog.confirm(tr("保存“")+item.name+tr("”的远程更新设置")+(item.enabled?tr("并立即拉取，成功后替换当前接口的整份 JSON。"):tr("；接口已停用，启用后按间隔拉取。"))+(dirty?tr("当前未保存的 JSON 修改将被替换。"):'')+tr("其他接口不受影响，继续吗？"),{title:tr("更新接口数据"),accept:tr("保存并更新")}))return;
    }
    if(mode==='post'&&(key&&!/^[\x21-\x7e]{16,128}$/.test(key)||!key&&!item.source?.keyConfigured)){sourceMessage(tr("POST 上报密钥须为 16–128 位可打印 ASCII 字符，不能含空格。"),'error');byId('datasetPostKey').focus();return;}
    if(mode==='post'&&!await PageDialog.confirm(tr("保存“")+item.name+tr("”的 POST 上报设置。外部程序将按电脑 ID 更新一条记录，其他电脑记录保留。"),{title:tr("保存 POST 设置"),accept:tr("保存设置")}))return;
    pendingItems.add(id);++epoch;++listSerial;controls();let configured=false;
    sourceMessage(tr("正在保存“")+item.name+tr("”的数据来源…"),'pending');
    try{
      const payload={mode,url,seconds};if(key)payload.key=key;
      const response=await request('/api/datasets/'+encodeURIComponent(id)+'/source',{method:'PUT',headers:{'Content-Type':'application/json','If-Match':item.etag},body:JSON.stringify(payload)});
      if(!response.ok)throw Error(await response.text());
      applyMetadata(JSON.parse(await response.text()));
      configured=true;if(selected?.id===id){sourceDirty=false;}
      if(mode==='remote'&&url&&item.enabled){
        const result=await request('/api/datasets/'+encodeURIComponent(id)+'/refresh',{method:'POST',headers:{'If-Match':JSON.parse(await response.text()).etag}});
        if(!result.ok)throw Error(await result.text());
        applyMetadata(JSON.parse(await result.text()));
        if(selected?.id===id)dirty=false;
      }
      sourceMessage('“'+item.name+'”'+(mode==='remote'?(item.enabled?tr("设置已保存，数据已更新（Demo 模拟，未访问远程地址）。"):tr("设置已保存，接口停用期间不拉取。")):mode==='post'?tr("POST 上报设置已保存。"):tr("已改为手动编辑，现有数据保留。")),'success');
    }catch(error){sourceMessage((feedbackUncertain(error)?tr("请求中断，设置或数据的更新结果未确认；本地草稿保留，请重新连接后核对。"):configured?tr("设置已保存；本次更新失败，旧数据和本地草稿保留。"):tr("设置保存失败，原来源和数据保留。"))+' '+feedbackError(error),'error');}
    finally{pendingItems.delete(id);controls();}
    await refreshList();if(selected?.id===id)await poll();
  });
  editor.addEventListener('input',()=>{jsonFeedbackLocked=false;dirty=true;controls();draftStatus();});
  function transformJSON(compact){
    if((compact?compressButton:formatButton).disabled)return;
    try{
      JSON.parse(editor.value);
      // Transform original tokens without rounding numbers or rewriting escapes.
      const tokens=editor.value.match(/"(?:[^"\\]|\\.)*"|[^\s"{}\[\],:]+|[{}\[\],:]/g);
      let depth=0,formatted='';
      if(compact)formatted=tokens.join('');
      else for(let i=0;i<tokens.length;++i){
        const token=tokens[i],previous=tokens[i-1];
        if(token==='{'||token==='['){formatted+=token;depth++;if(tokens[i+1]!=='}'&&tokens[i+1]!==']')formatted+='\n'+'  '.repeat(depth);}
        else if(token==='}'||token===']'){depth--;if(previous!=='{'&&previous!=='[')formatted+='\n'+'  '.repeat(depth);formatted+=token;}
        else if(token===',')formatted+=',\n'+'  '.repeat(depth);
        else if(token===':')formatted+=': ';else formatted+=token;
      }
      editor.value=formatted;dirty=true;controls();if(remoteTag!==baseTag){jsonFeedbackLocked=false;draftStatus();}else result((compact?tr("压缩"):tr("格式化"))+tr("完成，请保存。"),'success');
    }catch(error){result(tr("JSON 格式错误：")+feedbackError(error),'error');}
  }
  formatButton.addEventListener('click',()=>transformJSON(false));
  compressButton.addEventListener('click',()=>transformJSON(true));
  reloadButton.addEventListener('click',async()=>{
    if(saving||mutating||!selected||pendingItems.has(selected.id)||sourceMode!=='manual')return;
    if(dirty&&!await PageDialog.confirm(tr("载入最新数据会丢弃当前未保存的修改，继续吗？"),{title:tr("载入最新数据"),accept:tr("放弃草稿并载入"),danger:true}))return;
    saving=true;epoch++;const startedAt=epoch,id=selected.id;controls();result(tr("正在载入最新数据…"),'pending');
    try{
      const response=await request(contentUrl(id));if(!response.ok)throw Error('HTTP '+response.status);
      const raw=await response.text(),tag=response.headers.get('ETag');if(!tag)throw Error(tr("未返回版本信息"));
      if(startedAt!==epoch)return;render(raw,tag);result(tr("已载入最新数据。"),'success');
    }catch(error){result(tr("载入失败，当前草稿已保留：")+feedbackError(error),'error');}
    finally{saving=false;controls();}
  });
  saveButton.addEventListener('click',async()=>{
    if(saving||mutating||!selected||pendingItems.has(selected.id)||!loaded||!dirty||remoteTag!==baseTag||sourceMode!=='manual'||modeOf(selected)!=='manual')return;
    let body;
    try{
      const value=JSON.parse(editor.value);if(value===null||typeof value!=='object')throw Error(tr("顶层必须是对象或数组"));
      body=editor.value.trim()+'\n';if(!maxBytes||new TextEncoder().encode(body).length>maxBytes)throw Error(tr("内容超过 ")+maxBytes+tr(" 字节"));
    }catch(error){result(tr("无法保存：")+feedbackError(error),'error');return;}
    saving=true;epoch++;controls();result(tr("正在保存…"),'pending');
    try{
      const response=await request(contentUrl(selected.id),{method:'PUT',headers:{'Content-Type':'application/json','If-Match':baseTag},body});
      if(response.status===412){remoteTag='';throw Error(tr("其他客户端已更新数据。请复制草稿后载入最新数据"));}
      if(response.status===409)throw Error(tr("接口已切换为自动来源，请确认切换回手动编辑后重试"));
      if(!response.ok)throw Error('HTTP '+response.status+' '+await response.text());
      const tag=response.headers.get('ETag');if(!tag)throw Error(tr("保存结果未知，请载入最新数据确认"));
      render(body,tag);result(tr("演示数据保存成功，仅当前页面生效，刷新即还原。"),'success');
    }catch(error){result(tr("保存失败，草稿已保留：")+feedbackError(error),'error');}
    finally{saving=false;controls();}
    await refreshList();
  });
  window.DataCard={poll,refreshList,hasDraft:()=>dirty||sourceDirty,setHost(ip,hostname){if(host!==ip||lanHostname!==(hostname||'')){host=ip;lanHostname=hostname||'';renderList();}}};
  window.addEventListener('c3-languagechange',()=>{renderList();});
  refreshList();setInterval(()=>{if(!document.hidden)poll();},2000);
  setInterval(()=>{if(!document.hidden&&!saving&&!mutating)refreshList();},10000);
  document.addEventListener('visibilitychange',()=>{if(!document.hidden){refreshList();poll();}});
})();
