/* UI-only localization. Never translate user data or persist device settings. */
(() => {
  'use strict';
  const I18n=(()=>{
  const EN=/* C3_TRANSLATIONS */{};
  const language=(navigator.languages?.[0]||navigator.language||'en').toLowerCase().startsWith('zh')?'zh-CN':'en';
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
  }
  function server(text){
    // Only called for trusted control/status messages, never JSON document bodies.
    if(language!=='en')return text;
    if(Object.hasOwn(EN,text))return EN[text];
    return text.replace(/^导入成功：(\d+) 条规则；跳过无效项 (\d+)，合并重复项 (\d+)。$/,
      'Imported $1 rules; skipped $2 invalid entries and $3 duplicates.');
  }
  scan();
  return {t,scan,server,locale:()=>language};
  })();
  // document.write() replaces the login DOM within the same Window. Keep
  // declarations scoped and replace the page-specific translation dictionary.
  window.I18n=I18n;
  window.tr=I18n.t;
})();
