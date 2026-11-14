#pragma once
// Generated UI localization; used only during Wi-Fi setup.
static const char PORTAL_I18N_SCRIPT[] PROGMEM = R"PORTAL(<script>/* UI-only localization. Never translate user data or persist device settings. */
'use strict';
const I18n=(()=>{
  const EN={"正在":"Switching filtering: "," 字节":" bytes","密码":"Password","Wi-Fi 配网":"Wi-Fi setup","C3 AdBlock Wi-Fi 配网":"C3 AdBlock · Wi-Fi setup","选择或输入路由器的 Wi-Fi 名称，再填写密码。保存后设备将重启并连接该网络。":"Select or enter your router's Wi-Fi name and password. The device restarts and connects after saving.","选择或输入 Wi-Fi 名称":"Select or enter Wi-Fi name","Wi-Fi 名称":"Wi-Fi name","Wi-Fi 密码（开放网络可留空）":"Wi-Fi password (blank for open networks)","Wi-Fi 密码":"Wi-Fi password","保存并连接":"Save and connect","配网信息已保存":"Wi-Fi settings saved","配网信息已保存，设备正在重启并连接":"Wi-Fi settings saved. Restarting and connecting to","请将手机切回同一个路由器的 Wi-Fi，然后访问":"Reconnect your phone to the same router's Wi-Fi, then open","。":".","如果无法打开，可在路由器中查看设备 IP，再用 IP 访问。":"If it does not open, find the device IP in your router and open that address.","Wi-Fi 名称须为 1–32 字节，密码不能超过 64 字节。":"Wi-Fi name must be 1–32 bytes; password must not exceed 64 bytes.","无法保存配网信息。":"Unable to save Wi-Fi settings.","配网信息保存失败，请重试。":"Unable to save Wi-Fi settings. Try again.","🛡 C3 AdBlock — Wi-Fi 配网":"🛡 C3 AdBlock — Wi-Fi setup","✅ 配网信息已保存，设备正在重启并连接":"✅ Wi-Fi settings saved. Restarting and connecting to"};
  const key='c3-ui-language';
  let language='en';
  try{const saved=localStorage.getItem(key);language=saved==='en'||saved==='zh-CN'?saved:(navigator.languages?.[0]||navigator.language||'en').toLowerCase().startsWith('zh')?'zh-CN':'en';}
  catch(_){language=(navigator.language||'en').toLowerCase().startsWith('zh')?'zh-CN':'en';}
  const records=[],seen=new WeakMap(),ignored='script,style,textarea,input,pre,code,[data-i18n-ignore]';
  const t=text=>language==='en'&&Object.hasOwn(EN,text)?EN[text]:text;
  function remember(node,attribute,original){
    if(!Object.hasOwn(EN,original.trim()))return;
    let fields=seen.get(node);if(!fields){fields=new Set();seen.set(node,fields);}
    if(fields.has(attribute))return;fields.add(attribute);
    records.push({node,attribute,original,last:original});
  }
  function scan(root=document){
    const walker=document.createTreeWalker(root,NodeFilter.SHOW_TEXT);
    while(walker.nextNode()){
      const node=walker.currentNode;
      if(!node.parentElement?.closest(ignored))remember(node,'',node.textContent);
    }
    for(const node of root.querySelectorAll('[title],[placeholder],[aria-label]')){
      if(node.closest('script,style,pre,code,[data-i18n-ignore]'))continue;
      for(const attribute of ['title','placeholder','aria-label'])if(node.hasAttribute(attribute))remember(node,attribute,node.getAttribute(attribute));
    }
    apply();
  }
  function apply(){
    document.documentElement.lang=language;
    for(const record of records){
      const {node,attribute,original}=record;if(!node.isConnected)continue;
      const current=attribute?node.getAttribute(attribute):node.textContent;
      // Dynamic controllers own their content once it differs from this snapshot.
      if(current!==record.last)continue;
      const value=original.replace(original.trim(),t(original.trim()));
      if(attribute)node.setAttribute(attribute,value);else node.textContent=value;
      record.last=value;
    }
    for(const button of document.querySelectorAll('[data-language-toggle]')){
      button.textContent=language==='en'?'中文':'English';
      button.title=language==='en'?'切换到中文':'Switch to English';
      button.setAttribute('aria-label',language==='en'?'切换到中文':'Switch to English');
    }
  }
  function set(next){
    if(!['zh-CN','en'].includes(next)||next===language)return;
    language=next;try{localStorage.setItem(key,next);}catch(_){}
    apply();window.dispatchEvent(new Event('c3-languagechange'));
  }
  function server(text){
    // Only called for trusted control/status messages, never JSON document bodies.
    if(language!=='en')return text;
    if(Object.hasOwn(EN,text))return EN[text];
    return text.replace(/^导入成功：(\d+) 条规则；跳过无效项 (\d+)，合并重复项 (\d+)。$/,
      'Imported $1 rules; skipped $2 invalid entries and $3 duplicates.');
  }
  document.addEventListener('click',event=>{if(event.target.closest('[data-language-toggle]'))set(language==='en'?'zh-CN':'en');});
  scan();
  return {t,set,scan,server,locale:()=>language};
})();
const tr=I18n.t;
</script>)PORTAL";
