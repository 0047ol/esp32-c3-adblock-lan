/* Standalone simulation; no request reaches a device or remote server. */
(()=>{'use strict';
  const seed=()=>({datasets:[
      {id:'config',name:'设备配置',path:'/data/config',enabled:true,raw:JSON.stringify({refresh_seconds:30,features:{lighting:true,notifications:false}},null,2),version:1},
      {id:'schedule',name:'定时任务',path:'/data/schedule',enabled:false,raw:JSON.stringify({tasks:[{time:'08:00',action:'on'},{time:'22:00',action:'off'}]},null,2),version:1},
    ],
  });
  let state=seed();
  let network={revision:0,available:true,hostname:'c3data',mode:'dhcp',ip:'0.0.0.0',mask:'0.0.0.0',gateway:'0.0.0.0',dns1:'0.0.0.0',dns2:'0.0.0.0',currentIp:'192.0.2.20',currentMask:'255.255.255.0',currentGateway:'192.0.2.1',currentDns1:'223.5.5.5',currentDns2:'119.29.29.29',pending:false,confirmSeconds:0};
  document.addEventListener('click',event=>{
    const link=event.target.closest('#dataJsonUrl');if(!link)return;
    event.preventDefault();
    const item=state.datasets.find(item=>new URL(link.href,location.href).pathname===item.path);
    const enabled=item?.enabled,url=URL.createObjectURL(new Blob([enabled?item.raw:'接口已停用或不存在（404）。'],{type:enabled?'application/json':'text/plain;charset=utf-8'}));
    window.open(url,'_blank','noopener');setTimeout(()=>URL.revokeObjectURL(url),30000);
  });
  let datasetSequence=0;
  const endpointLimit=64,maxBytes=256*1024;
  const start=Date.now();
  const text=(body,status=200,headers={})=>new Response(body,{status,headers:{'Content-Type':'text/plain; charset=utf-8',...headers}});
  const json=(body,status=200)=>text(JSON.stringify(body),status,{'Content-Type':'application/json; charset=utf-8'});
  const failure=message=>text(message,400);
  function stats(){return {

    hostname:network.hostname,ip:'192.0.2.20',mac:'02:00:00:00:00:20',version:'2026.12.08-data-demo.2',
    heap:172160,heapTotal:253636,heapFreePct:67.9,heapMin:160000,heapLargest:147444,
    cpuUsage:12.8,cpuMHz:160,cpuCores:1,fsUsed:126976,fsTotal:1376256,sampleMs:1000,
    rssi:-62,temp:48.5,uptimeSeconds:7200+Math.floor((Date.now()-start)/1000),defcreds:false,
  };}
  const datasetTag=item=>'"demo-'+item.id+'-'+item.version+'"';
  const sourceDefaults=()=>({mode:'manual',url:'',seconds:86400,status:'尚未更新',error:false,lastSuccess:0,nextUpdate:0,key:'',keyConfigured:false});
  const sourceOf=item=>item.source||sourceDefaults();
  const datasetMeta=item=>{const source=sourceOf(item);return {id:item.id,name:item.name,path:item.path,enabled:item.enabled,bytes:new TextEncoder().encode(item.raw).length,etag:datasetTag(item),source:{mode:source.mode||(source.url?'remote':'manual'),url:source.url,seconds:source.seconds,status:source.status,error:source.error,keyConfigured:Boolean(source.key),lastSuccess:source.lastSuccess,nextUpdate:source.nextUpdate}};};
  const remoteFixtures=new Map();
  function refreshDataset(item,now=Date.now()){
    const source=item.source;
    if((source?.mode||(source?.url?'remote':'manual'))!=='remote'||!source?.url||!item.enabled)return text('接口已停用或未使用远程拉取。',409);
    source.nextUpdate=now+source.seconds*1000;
    try{
      // Preview fixtures only: never fetch the entered URL, even on a timer.
      const fixture=remoteFixtures.get(source.url)||{status:200,body:'{"example":"remote JSON","values":[1,2,3]}'};
      if(fixture.status!==200)throw Error('远程 HTTP '+fixture.status);
      if(new TextEncoder().encode(fixture.body).length>maxBytes)throw Error('远程 JSON 超过 256 KiB');
      const value=JSON.parse(fixture.body);
      if(value===null||typeof value!=='object')throw Error('JSON 顶层须为对象或数组');
      const raw=fixture.body.trim()+'\n';
      if(new TextEncoder().encode(raw).length>maxBytes)throw Error('保存后的 JSON 超过 256 KiB');
      if(item.raw!==raw){item.raw=raw;++item.version;}
      source.lastSuccess=now;source.error=false;source.status='最近成功：'+new Date(now).toLocaleTimeString('zh-CN',{hour12:false})+' · Demo 模拟，未访问远程地址';
      return json(datasetMeta(item));
    }catch(error){source.error=true;source.status='更新失败，旧数据保留：'+error.message;return text(source.status,502);}
  }
  function runRemoteUpdates(now=Date.now()){
    for(const item of state.datasets){const source=item.source;if(item.enabled&&source?.url&&(source.mode||'remote')==='remote'&&source.nextUpdate&&source.nextUpdate<=now)refreshDataset(item,now);}
  }
  function saveDataset(item,raw,headers){
    if(headers.get('If-Match')!==datasetTag(item))return text('版本已变化，请重新载入。',412);
    const value=JSON.parse(raw);
    if(value===null||typeof value!=='object')return failure('JSON 顶层须为对象或数组。');
    if(new TextEncoder().encode(raw).length>maxBytes)return text('JSON 最多 256 KiB。',413);
    if(item.source?.mode&&item.source.mode!=='manual')return text('接口处于自动数据来源，请先改为手动编辑。',409);
    if(item.raw!==raw){item.raw=raw;++item.version;}
    return text(JSON.stringify({ok:true,etag:datasetTag(item)}),200,{'Content-Type':'application/json; charset=utf-8',ETag:datasetTag(item)});
  }
  window.DemoAPI={reset(){state=seed();remoteFixtures.clear();},snapshot:()=>structuredClone(state),setRemoteResponse(url,response){remoteFixtures.set(url,{...response});},runRemoteUpdates};
  setInterval(()=>runRemoteUpdates(),1000);
  window.fetch=async function(input,options={}){
    const url=new URL(typeof input==='string'?input:input.url,'http://demo.invalid/');
    const path=url.pathname,query=url.searchParams,method=options.method||'GET';
    const headers=new Headers(options.headers||{});
    // Small asynchronous delay makes busy states and pending selection observable.
    await new Promise(resolve=>setTimeout(resolve,55));
    if(options.signal?.aborted)throw new DOMException('请求已取消','AbortError');
    try{
      if(path==='/stats.json'&&method==='GET')return json(stats());
      if(path==='/api/network'&&method==='GET')return json(network);
      if(path==='/api/data'||path==='/data.json'||path.startsWith('/data/')){
        const item=state.datasets.find(item=>item.path===path);
        const cors={'Access-Control-Allow-Origin':'*','Access-Control-Allow-Methods':'GET, OPTIONS','Access-Control-Allow-Headers':'If-None-Match','Access-Control-Expose-Headers':'ETag','Cache-Control':'no-cache'};
        if(method==='OPTIONS')return new Response(null,{status:204,headers:cors});
        if(method==='GET'){
          if(!item||!item.enabled)return text('接口已停用或不存在。',404,cors);
          const tag=datasetTag(item);
          if(headers.get('If-None-Match')===tag)return new Response(null,{status:304,headers:{...cors,ETag:tag}});
          return text(item.raw,200,{...cors,'Content-Type':'application/json; charset=utf-8',ETag:tag});
        }
      }
      if(headers.get('X-Requested-With')!=='c3-adblock')return text('Missing operation header',403);
      if(path==='/api/network'&&method==='PUT'){
        const [revision,mode,ip,mask,gateway,dns1,dns2,hostname]=String(options.body).split('\n');
        if(Number(revision)!==network.revision||network.pending)return text('network_conflict',409);
        const changed=hostname!==network.hostname||mode!==network.mode||mode==='static'&&[ip,mask,gateway,dns1,dns2].some((v,i)=>v!==[network.ip,network.mask,network.gateway,network.dns1,network.dns2][i]);
        if(changed)network={...network,revision:network.revision+1,hostname,mode,ip,mask,gateway,dns1,dns2,pending:true,confirmSeconds:120};
        return json({changed});
      }
      if(path==='/api/network/confirm'&&method==='POST'){
        if(Number(options.body)!==network.revision)return text('network_conflict',409);
        network.pending=false;network.revision++;return text('ok');
      }
      if(path==='/api/datasets'&&method==='GET')return json({items:state.datasets.map(datasetMeta),limit:endpointLimit,maxBytes});
      if(path==='/api/datasets'&&method==='POST'){
        const payload=JSON.parse(String(options.body||'')),name=typeof payload.name==='string'?payload.name.trim():'',slug=payload.slug;
        if(!name||name.length>24)return failure('接口名称为 1–24 个字符。');
        if(typeof slug!=='string'||!/[a-z0-9]/.test(slug)||!/^[a-z0-9][a-z0-9_-]{0,31}$/.test(slug))return failure('路径使用 1–32 位小写字母、数字、短横线或下划线，以字母或数字开头。');
        if(state.datasets.length>=endpointLimit)return text('最多创建 '+endpointLimit+' 个接口。',409);
        if(state.datasets.some(item=>item.path==='/data/'+slug))return text('接口路径已存在。',409);
        if(state.datasets.some(item=>item.name===name))return text('接口名称已存在。',409);
        const item={id:'custom'+(++datasetSequence),name,path:'/data/'+slug,enabled:true,raw:'{}\n',version:1};
        state.datasets.push(item);return json(datasetMeta(item),201);
      }
      const datasetRoute=path.match(/^\/api\/datasets\/([a-zA-Z0-9_-]+)(\/(?:content|source|refresh))?$/);
      if(datasetRoute){
        const item=state.datasets.find(item=>item.id===datasetRoute[1]);
        if(!item)return text('接口已删除，请刷新列表。',404);
        if(datasetRoute[2]==='/source'&&method==='PUT'){
          if(headers.get('If-Match')!==datasetTag(item))return text('接口数据已变化，请刷新后重试。',412);
          const payload=JSON.parse(String(options.body||''));
          const mode=payload.mode||(payload.url?'remote':'manual');
          if(!['manual','remote','post'].includes(mode)||typeof payload.url!=='string'||payload.url.length>1024||!Number.isInteger(payload.seconds)||payload.seconds<1||payload.seconds>2592000)return failure('来源或更新间隔无效。');
          if(mode==='remote'&&!payload.url)return failure('远程拉取需要配置地址。');
          if(payload.url){let parsed;try{parsed=new URL(payload.url);}catch{return failure('请填写有效 HTTP / HTTPS 地址。');}if(!['http:','https:'].includes(parsed.protocol)||/\s/.test(payload.url))return failure('请填写有效 HTTP / HTTPS 地址。');}
          const prior=sourceOf(item),key=payload.clearKey?'':payload.key||prior.key||'';
          if(mode==='post'&&key.length<16)return failure('POST 上报密钥至少需要 16 位。');
          item.source={...prior,mode,url:payload.url||prior.url,seconds:payload.seconds,key,error:false,status:mode==='remote'?'设置已保存，等待更新':mode==='post'?'鉴权 POST 上报已启用':'手动编辑',nextUpdate:mode==='remote'&&item.enabled?Date.now()+payload.seconds*1000:0};
          return json(datasetMeta(item));
        }
        if(datasetRoute[2]==='/refresh'&&method==='POST'){
          if(headers.get('If-Match')!==datasetTag(item))return text('接口数据已变化，请刷新后重试。',412);
          return refreshDataset(item);
        }
        if(datasetRoute[2]==='/content'){
          if(method==='GET'){
            const tag=datasetTag(item);
            if(headers.get('If-None-Match')===tag)return new Response(null,{status:304,headers:{ETag:tag}});
            return text(item.raw,200,{'Content-Type':'application/json; charset=utf-8',ETag:tag});
          }
          if(method==='PUT')return saveDataset(item,String(options.body||''),headers);
        }else if(!datasetRoute[2]&&['PATCH','DELETE'].includes(method)){
          if(headers.get('If-Match')!==datasetTag(item))return text('接口数据已变化，请刷新后重试。',412);
          if(method==='DELETE'){state.datasets=state.datasets.filter(other=>other!==item);return json({ok:true});}
          const payload=JSON.parse(String(options.body||''));
          if(!Object.keys(payload).length||(payload.enabled!==undefined&&typeof payload.enabled!=='boolean')||Object.keys(payload).some(key=>!['enabled','name','slug'].includes(key)))return failure('只允许更改名称、路径或启用状态。');
          const changed={...item};
          if(payload.name!==undefined){const name=typeof payload.name==='string'?payload.name.trim():'';if(!name||[...name].length>24||state.datasets.some(other=>other!==item&&other.name===name))return failure('名称无效或重复。');changed.name=name;}
          if(payload.slug!==undefined){if(typeof payload.slug!=='string'||!/^[a-z0-9][a-z0-9_-]{0,31}$/.test(payload.slug))return failure('路径无效。');const path='/data/'+payload.slug;if(state.datasets.some(other=>other!==item&&other.path===path))return text('接口路径已存在。',409);changed.path=path;}
          if(payload.enabled!==undefined){changed.enabled=payload.enabled;if(changed.source)changed.source={...changed.source,nextUpdate:payload.enabled&&(changed.source.mode||'remote')==='remote'&&changed.source.url?Date.now()+changed.source.seconds*1000:0};}
          Object.assign(item,changed);return json(datasetMeta(item));
        }
        return text('不支持此操作。',405);
      }
      if(path==='/forgetwifi')return text('Demo: Wi-Fi settings would be cleared.');
      if(path==='/update'&&method==='POST')return text('Demo: firmware was not uploaded.');
      return text('此路径尚未在演示中实现；不会向设备发送请求。',404);
    }catch(error){return failure(error.message+' 本次操作未提交。');}
  };
})();
