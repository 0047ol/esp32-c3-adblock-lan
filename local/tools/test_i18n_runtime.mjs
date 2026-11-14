import {readFileSync} from 'node:fs';
import vm from 'node:vm';
import test from 'node:test';
import assert from 'node:assert/strict';

const runtime=readFileSync(new URL('../demo/i18n.js',import.meta.url),'utf8');
function context(language){
  const root={lang:''};
  const document={documentElement:root,createTreeWalker:()=>({nextNode:()=>false}),querySelectorAll:()=>[]};
  const window={};
  return vm.createContext({window,document,navigator:{languages:[language],language},NodeFilter:{SHOW_TEXT:4},
    localStorage:{getItem(){throw Error('UI must not read a saved language');},setItem(){throw Error('UI must not persist language');}}});
}

test('same Window supports fresh page dictionaries after document replacement',()=>{
  const ctx=context('en-US');
  vm.runInContext(runtime.replace('/* C3_TRANSLATIONS */{}','{"登录":"Sign in"}'),ctx);
  assert.equal(ctx.window.tr('登录'),'Sign in');
  const loginRuntime=ctx.window.I18n;
  vm.runInContext(runtime.replace('/* C3_TRANSLATIONS */{}','{"退出登录":"Log out"}'),ctx);
  assert.notEqual(ctx.window.I18n,loginRuntime);
  assert.equal(ctx.window.tr('退出登录'),'Log out');
  assert.equal(ctx.window.tr('登录'),'登录');
});

test('browser locale selects Chinese variants or English without saved preferences',()=>{
  for(const [locale,expected] of [['zh-CN','zh-CN'],['zh-TW','zh-CN'],['en-US','en'],['de-DE','en']]){
    const ctx=context(locale);vm.runInContext(runtime,ctx);
    assert.equal(ctx.document.documentElement.lang,expected);
    assert.equal(ctx.window.I18n.locale(),expected);
  }
});

test('login, dashboard and setup have no manual language controls',()=>{
  for(const name of ['../demo/index.html','../demo/login.html','../src/main.cpp']){
    assert.doesNotMatch(readFileSync(new URL(name,import.meta.url),'utf8'),/data-language-toggle|id=languageToggle/);
  }
});
