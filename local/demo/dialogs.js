/* Page dialogs: async decisions, safe text rendering, keyboard and touch support. */
'use strict';
const PageDialog=(()=>{
  const layer=document.createElement('div');layer.id='pageDialog';layer.className='dialog-layer';layer.hidden=true;
  layer.innerHTML=tr("<section class=\"dialog-card\" role=\"dialog\" aria-modal=\"true\" aria-labelledby=\"dialogTitle\" aria-describedby=\"dialogMessage\"><div class=\"dialog-heading\"><h2 id=\"dialogTitle\"></h2><button type=\"button\" id=\"dialogClose\" class=\"icon-button\" title=\"取消\" aria-label=\"取消\">")+iconMarkup('close')+tr("</button></div><p id=\"dialogMessage\"></p><div class=\"dialog-actions\"><button type=\"button\" id=\"dialogCancel\">取消</button><button type=\"button\" id=\"dialogAccept\" class=\"primary\">确定</button></div></section>");
  document.body.append(layer);
  const title=layer.querySelector('#dialogTitle'),message=layer.querySelector('#dialogMessage');
  const cancel=layer.querySelector('#dialogCancel'),accept=layer.querySelector('#dialogAccept');
  const fields=document.createElement('div'),validation=document.createElement('p');
  fields.id='dialogFields';validation.id='dialogValidation';validation.className='message';validation.setAttribute('role','status');
  message.after(fields,validation);
  let pending=null,previous=null,background=[],validate=null;
  function close(answer){
    if(!pending)return;
    const resolve=pending;pending=null;layer.hidden=true;document.body.classList.remove('dialog-open');
    for(const [node,inert] of background)node.inert=inert;background=[];
    if(previous?.isConnected&&!previous.disabled)previous.focus({preventScroll:true});
    resolve(answer);
  }
  function confirm(text,options={}){
    // Never queue a second destructive action behind an existing decision.
    if(pending)return Promise.resolve(false);
    title.textContent=options.title||tr("确认操作");message.textContent=text;
    accept.textContent=options.accept||tr("确定");accept.className=options.danger?'danger':'primary';
    fields.replaceChildren();validation.hidden=true;validate=options.validate||null;
    for(const field of options.fields||[]){
      const label=document.createElement('label'),input=document.createElement('input');
      label.textContent=field.label;input.name=field.name;input.type=field.type||'text';
      input.value=field.value||'';input.autocomplete='off';input.setAttribute('aria-label',field.label);
      if(field.maxLength)input.maxLength=field.maxLength;
      label.append(input);fields.append(label);
    }
    cancel.textContent=options.cancel||tr("取消");previous=document.activeElement;
    background=[...document.body.children].filter(node=>node!==layer&&node.tagName!=='SCRIPT').map(node=>[node,node.inert]);
    for(const [node] of background)node.inert=true;
    layer.hidden=false;document.body.classList.add('dialog-open');
    const result=new Promise(resolve=>pending=resolve);cancel.focus();return result;
  }
  layer.querySelector('#dialogClose').addEventListener('click',()=>close(false));
  cancel.addEventListener('click',()=>close(false));accept.addEventListener('click',()=>{
    const values=Object.fromEntries([...fields.querySelectorAll('input')].map(input=>[input.name,input.value]));
    const problem=validate?.(values);
    if(problem){validation.textContent=problem;validation.hidden=false;fields.querySelector('input')?.focus();return;}
    close(fields.childElementCount?values:true);
  });
  layer.addEventListener('click',event=>{if(event.target===layer)close(false);});
  layer.addEventListener('keydown',event=>{
    if(event.key==='Escape'){event.preventDefault();event.stopPropagation();close(false);}
    if(event.key==='Tab'){
      const controls=[...layer.querySelectorAll('button:not(:disabled),input:not(:disabled)')],index=controls.indexOf(document.activeElement);
      if(event.shiftKey&&index<=0){event.preventDefault();controls.at(-1).focus();}
      else if(!event.shiftKey&&index===controls.length-1){event.preventDefault();controls[0].focus();}
    }
  });
  return {confirm,cancel:()=>close(false)};
})();

// Keep validation inline; suppress browser validation bubbles.
for(const form of document.forms)form.noValidate=true;
document.addEventListener('submit',event=>{
  const form=event.target;if(!(form instanceof HTMLFormElement))return;
  const input=form.querySelector(':invalid');
  if(input){event.preventDefault();event.stopImmediatePropagation();input.checkValidity();input.focus();}
},true);
function inputError(input){
  const v=input.validity;
  if(v.valueMissing)return tr("请填写此项。");
  if(v.patternMismatch)return input.id==='datasetSlug'?tr("路径只能使用小写字母、数字、短横线或下划线，首位须为字母或数字。"):tr("输入格式不正确。");
  if(v.rangeUnderflow||v.rangeOverflow)return tr("请输入 ")+input.min+tr(" 至 ")+input.max+tr(" 范围内的数值。");
  if(v.stepMismatch||v.badInput)return tr("请输入有效整数。");
  if(v.tooLong)return tr("最多允许 ")+input.maxLength+tr(" 个字符。");
  return tr("输入格式不正确，请检查后重试。");
}
document.addEventListener('invalid',event=>{
  event.preventDefault();
  const input=event.target,form=input.form;
  const id=({datasetCreateForm:'datasetMessage',datasetRemoteForm:'datasetMessage',clientLabelForm:'clientMessage',upf:'upmsg',fwf:'fwmsg',loginForm:'loginError'})[form?.id];
  if(id){
    const message=document.getElementById(id);message.hidden=false;
    if(id==='datasetMessage'){
      if(form.id==='datasetRemoteForm')document.getElementById('datasetSourceFeedback').append(message);
      else document.getElementById('datasetCreateForm').after(message);
    }
    setFeedback(id,inputError(input),'error');
  }
},true);
