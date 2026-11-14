/* Follow the operating system; no saved preference or device configuration. */
(() => {
  'use strict';
  const preference=window.matchMedia('(prefers-color-scheme: light)');
  const render=()=>{document.documentElement.dataset.theme=preference.matches?'light':'dark';};
  render();
  if(preference.addEventListener)preference.addEventListener('change',render);
  else preference.addListener(render);
})();
