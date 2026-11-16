/* Standalone UI prototype. Every fetch is intercepted; never forwards to a
 * device, remote update source or network service. Data lives in this tab. */
(() => {
  'use strict';
  const samplePublic=[
    'ads.example.com','*.ads.example.net','analytics.example.org','beacon.example.com',
    'metrics.example.net','pixel.example.org','telemetry.example.com','tracker.example.net',
    ...Array.from({length:67},(_,i)=>(i%3===0?'ads':i%3===1?'tracker':'metrics')+String(i+1).padStart(2,'0')+'.example.com'),
  ];
  const seed=()=>({
    clients:[
      {ip:'192.0.2.10',mac:'02:00:00:00:00:10',blocked:856,allowed:2940,banned:false},
      {ip:'192.0.2.12',mac:'02:00:00:00:00:12',blocked:42,allowed:1960,banned:false},
      {ip:'192.0.2.23',mac:'02:00:00:00:00:23',blocked:615,allowed:1024,banned:true},
      {ip:'192.0.2.31',mac:'02:00:00:00:00:31',blocked:18,allowed:836,banned:false,whitelisted:true},
      {ip:'192.0.2.46',mac:'00:00:00:00:00:00',blocked:12,allowed:402,banned:false},
      {ip:'192.0.2.58',mac:'02:00:00:00:00:58',blocked:207,allowed:0,banned:true},
    ],
    custom:['*.ads.example.com','telemetry.example.org','metrics.example.net','tracker.example.com','*.beacon.example.net'],
    publicHashes:hashesFromNames(samplePublic),publicVersion:1,
    blocking:true,upurl:'',upiv:24,upivSeconds:86400,upformat:'auto',upfield:'',upstat:'尚未更新',
  });
  let state=seed();
  let network={revision:0,available:true,hostname:'c3adblock',mode:'dhcp',ip:'0.0.0.0',mask:'0.0.0.0',gateway:'0.0.0.0',dns1:'0.0.0.0',dns2:'0.0.0.0',currentIp:'192.0.2.20',currentMask:'255.255.255.0',currentGateway:'192.0.2.1',currentDns1:'223.5.5.5',currentDns2:'119.29.29.29',pending:false,confirmSeconds:0};
  const start=Date.now();
  const text=(body,status=200,headers={})=>new Response(body,{status,headers:{'Content-Type':'text/plain; charset=utf-8',...headers}});
  const json=(body,status=200)=>text(JSON.stringify(body),status,{'Content-Type':'application/json; charset=utf-8'});
  const failure=message=>text(message,400);
  function normalize(value){
    if(typeof value!=='string')throw Error('规则必须是域名字符串。');
    const domain=value.trim().toLowerCase().replace(/\.$/,'');
    const base=domain.startsWith('*.')?domain.slice(2):domain;
    if(base.length>253||!base.includes('.')||!base.split('.').every(label=>/^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$/.test(label)))throw Error('无效域名：'+value+'。请填写域名或 *.example.com，不要填写完整 URL。');
    return domain;
  }
  function bodyLines(options){
    const body=String(options.body||'');
    if(new TextEncoder().encode(body).length>16384)throw Error('单次批量输入最多 16 KiB，请分批提交。');
    const lines=body.split(/\r?\n/).map(s=>s.trim()).filter(Boolean);
    if(!lines.length)throw Error('请至少选择或填写一项。');
    if(lines.length>200)throw Error('每次最多处理 200 项。');
    return lines;
  }
  // This models the firmware's 40-bit FNV-1a values, never a plaintext index.
  // Names above are browser-only seed fixtures and are discarded on import.
  function hash(domain){let h=0xcbf29ce484222325n;for(const c of domain){h^=BigInt(c.charCodeAt(0));h=BigInt.asUintN(64,h*0x100000001b3n);}return BigInt.asUintN(40,h).toString(16).padStart(10,'0');}
  function hashesFromNames(names){return [...new Set(names.map(hash))].sort();}
  function updateHashes(hashes){state.publicHashes=hashes;++state.publicVersion;}
  function updatePublic(domains){updateHashes(hashesFromNames(domains));}
  function stats(){return {
    ...structuredClone(state),publicHashes:undefined,
    hostname:network.hostname,ip:'192.0.2.20',mac:'02:00:00:00:00:20',version:'2026.11.14-local-demo.2',blocked:1750,allowed:7162,domains:state.publicHashes.length,
    heap:172160,heapTotal:253636,heapFreePct:67.9,heapMin:160000,heapLargest:147444,
    cpuUsage:12.8,cpuMHz:160,cpuCores:1,fsUsed:126976,fsTotal:1376256,dnsQps:8.2,dnsPending:1,dnsCapacity:8,sampleMs:1000,
    rssi:-62,temp:48.5,uptimeSeconds:7200+Math.floor((Date.now()-start)/1000),defcreds:false,
  };}
  function parseList(raw,format,field=''){
    if(format==='json'){
      let value=JSON.parse(raw);
      if(field){for(const part of field.split('.'))value=value?.[part];}
      else if(!Array.isArray(value)){
        const find=obj=>obj&&typeof obj==='object'?['domains','rules','list','data'].map(k=>obj[k]).find(Array.isArray):null;
        value=find(value)||find(value?.data);
      }
      if(!Array.isArray(value)||!value.length||!value.every(d=>typeof d==='string'))throw Error('JSON 须包含非空域名字符串数组。');
      const result=[];for(const item of value){try{result.push(normalize(item));}catch{}}
      if(!result.length)throw Error('没有有效域名，原名单保留。');return result;
    }
    const domains=[];
    for(let line of raw.replace(/^\uFEFF/,'').split(/\r?\n/)){
      line=line.trim();if(!line||/^[#!\[]/.test(line))continue;
      if(line.startsWith('@@'))throw Error('不支持例外规则 @@，原名单保留。');
      line=line.split('#')[0].trim();
      if(line.startsWith('||'))line=line.slice(2).replace(/\^$/,'');
      const parts=line.split(/\s+/);if(['0.0.0.0','127.0.0.1','::','::1'].includes(parts[0]))parts.shift();
      for(const item of parts){try{domains.push(normalize(item));}catch{}}
    }
    if(!domains.length)throw Error('没有有效域名，原名单保留。');return domains;
  }
  function exportBin(){
    const bytes=new Uint8Array(state.publicHashes.length*5);
    state.publicHashes.forEach((value,i)=>{let h=BigInt('0x'+value);for(let j=0;j<5;++j){bytes[i*5+j]=Number(h&255n);h>>=8n;}});
    return bytes;
  }
  function readBin(bytes){
    if(!bytes.length||bytes.length%5)throw Error('BIN 必须非空且按 5 字节对齐。');
    const hashes=[];let previous=-1n;
    for(let offset=0;offset<bytes.length;offset+=5){let h=0n;for(let i=0;i<5;++i)h|=BigInt(bytes[offset+i])<<BigInt(i*8);if(h<=previous)throw Error('BIN 哈希须严格升序且不重复。');previous=h;hashes.push(h.toString(16).padStart(10,'0'));}
    return hashes;
  }
  function check(domain){
    domain=normalize(domain);if(domain.startsWith('*.'))throw Error('请输入实际完整域名，例如 a.example.com；不要在检测框填写通配符。');
    const hashes=new Set(state.publicHashes);let current=domain;
    while(current){
      if(hashes.has(hash(current)))return {domain,matched:true,rule:current};
      if(current!==domain&&hashes.has(hash('*.'+current)))return {domain,matched:true,rule:'*.'+current};
      const dot=current.indexOf('.');if(dot<0||!current.slice(dot+1).includes('.'))break;current=current.slice(dot+1);
    }
    return {domain,matched:false,rule:null};
  }
  window.DemoAPI={reset(){state=seed();},hash,exportBin,snapshot:()=>structuredClone(state)};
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
      if(path!=='/api/blocklist/check'&&headers.get('X-Requested-With')!=='c3-adblock')return text('missing_csrf',403);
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
      if(path==='/api/clients/label'&&method==='POST'){
        const client=state.clients.find(item=>item.ip===(headers.get('X-Client-IP')||query.get('ip'))),payload=JSON.parse(String(options.body||''));
        if(!client)return text('客户端已不存在。',404);
        if(typeof payload.name!=='string'||[...payload.name].length>24||/[\x00-\x1f\x7f]/.test(payload.name))return failure('备注最多 24 字，不含控制字符。');
        client.label=payload.name.trim();return json({ok:true});
      }
      if(path==='/api/clients/batch'&&method==='POST'){
        const ips=[...new Set(bodyLines(options))],action=headers.get('X-Batch-Action')||query.get('action');
        if(!['ban','unban','whitelist','unwhitelist'].includes(action))return failure('无效操作。');
        if(ips.some(ip=>!state.clients.some(c=>c.ip===ip)))return failure('有客户端已不存在，请刷新后重试。本次未更改。');
        const add=action==='ban'||action==='whitelist',white=action==='whitelist'||action==='unwhitelist';
        const next=state.clients.map(c=>{
          if(!ips.includes(c.ip))return c;
          if(add)return {...c,banned:!white,whitelisted:white};
          return {...c,[white?'whitelisted':'banned']:false};
        });
        if(next.filter(c=>c.banned).length>32||next.filter(c=>c.whitelisted).length>32)return text('每类设备状态最多 32 台，本次未更改。',409);
        state.clients=next;
        const labels={ban:'禁用',unban:'解除禁用',whitelist:'加入白名单',unwhitelist:'移出白名单'};
        return text(tr('设备访问状态已保存。'));
      }
      if(path==='/api/rules/batch'&&method==='POST'){
        const domains=[...new Set(bodyLines(options).map(normalize))],action=headers.get('X-Batch-Action')||query.get('action');
        if(!['add','remove'].includes(action))return failure('无效操作。');
        const next=action==='add'?[...new Set([...state.custom,...domains])]:state.custom.filter(d=>!domains.includes(d));
        if(next.length>200)return text('最多保存 200 条规则，本次未写入。',409);
        const count=Math.abs(next.length-state.custom.length);state.custom=next;
        return text('演示：已'+(action==='add'?'添加 ':'删除 ')+count+' 条规则'+(action==='add'?'，重复项已跳过':'')+'。');
      }
      if(path==='/addblock'){
        const domain=normalize(query.get('d'));
        if(state.custom.includes(domain))return text('规则已存在。',409);
        if(state.custom.length>=200)return text('最多保存 200 条规则。',409);
        state.custom.push(domain);return text('演示：已添加规则。');
      }
      if(path==='/blocking'&&method==='POST'){state.blocking=query.get('enabled')==='1';return text('演示：已切换拦截状态。');}
      if(path==='/setupdate'){
        const raw=query.has('interval_s')?query.get('interval_s'):query.get('h');
        const seconds=query.has('interval_s')?Number(raw):Number(raw)*3600,url=query.get('u')||'';
        if(!raw||!/^\d+$/.test(raw)||!Number.isInteger(seconds)||seconds<1||seconds>2592000)return failure('更新间隔为 1 秒至 720 小时。');
        if(url&&(!/^https?:\/\/[^/?#\s]+(?:[^\s]*)$/i.test(url)||url.length>1024))return failure('请填写有效 HTTP / HTTPS 地址。');
        const format=query.get('f')||'auto',field=query.get('p')||'';
        if(!['auto','bin','txt','json'].includes(format)||field.length>127||(field&&!/^[A-Za-z0-9_-]+(?:\.[A-Za-z0-9_-]+)*$/.test(field)))return failure('源格式或 JSON 字段路径无效。');
        state.upurl=url;state.upivSeconds=seconds;state.upiv=seconds/3600;state.upformat=format;state.upfield=field;return text('演示：设置已更新，不会发起网络下载。');
      }
      if(path==='/fetchnow'){
        if(!state.upurl)return failure('请先填写并保存更新地址。');
        const format=['txt','json','bin'].includes(state.upformat)?state.upformat:'txt';
        if(format==='bin')updateHashes(hashesFromNames(samplePublic));
        else updatePublic(parseList(format==='json'?JSON.stringify({domains:samplePublic,data:{domains:samplePublic}}):samplePublic.join('\n'),format,state.upfield));
        state.upstat='演示：'+(format==='bin'?'BIN 校验完成':format.toUpperCase()+' 已转换为 BIN')+'，已替换公共名单，未访问填写的网址';return text(state.upstat);
      }
      if(path==='/blocklist'&&method==='GET')return state.publicHashes.length?new Response(exportBin(),{headers:{'Content-Type':'application/octet-stream'}}):text('公共名单为空。',404);
      if(path==='/blocklist'&&method==='DELETE'){updatePublic([]);return text('演示：公共名单已清空。');}
      if(path==='/upload'&&method==='POST'){
        const file=options.body?.get('f');if(!file)return failure('请选择文件。');
        if(file.size>8388608)return failure('文件最多 8 MiB。');
        if(file.name.toLowerCase().endsWith('.bin')){updateHashes(readBin(new Uint8Array(await file.arrayBuffer())));return text('演示：导入 '+state.publicHashes.length+' 条 BIN 哈希，未保存域名副本。');}
        const raw=await file.text();const domains=parseList(raw,file.name.toLowerCase().endsWith('.json')||/^[\s\uFEFF]*[\[{]/.test(raw)?'json':'txt');
        updatePublic(domains);return text('演示：导入 '+state.publicHashes.length+' 条哈希规则，仅在本页模拟；未保存域名副本。');
      }
      if(path==='/update')return text('这是界面演示，不会上传、烧录固件或重启设备。',400);
      if(path==='/forgetwifi')return text('这是界面演示，不会清除 Wi-Fi 或重启设备。');
      return text('此路径尚未在演示中实现；不会向设备发送请求。',404);
    }catch(error){return failure(error.message+' 本次操作未提交。');}
  };
})();
