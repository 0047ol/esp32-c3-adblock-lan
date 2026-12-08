'use strict';
// Keep operation results beside their controls; polling must not erase them.
function setFeedback(id,text,state='info'){
  const node=document.getElementById(id);if(!node)return;
  if(typeof state==='boolean')state=state?'error':'info';
  if(node.textContent===text&&node.dataset.state===state)return;
  node.classList.add('operation-feedback');
  node.dataset.state=state;node.dataset.error=String(state==='error');
  node.setAttribute('role',state==='error'?'alert':'status');
  node.setAttribute('aria-live',state==='error'?'assertive':'polite');
  node.textContent=text;
}
function feedbackError(error){
  if(error?.name==='AbortError')return tr("请求超时，请检查连接后重试。");
  const text=error?.message||String(error);
  const reasons={insufficient_storage:tr("存储空间不足。"),storage_unavailable:tr("存储暂不可用。"),insufficient_heap:tr("可用内存不足。"),invalid_rules:tr("域名规则无效。"),empty_batch:tr("请至少填写或选择一项。")};
  return reasons[text]||(/Failed to fetch|NetworkError|Load failed/i.test(text)?tr("网络连接失败，请检查设备是否在线。"):text);
}
function feedbackUncertain(error){return error?.name==='AbortError'||/Failed to fetch|NetworkError|Load failed/i.test(error?.message||'');}
