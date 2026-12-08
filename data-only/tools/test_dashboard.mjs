import {readFileSync} from 'node:fs';
import {gunzipSync} from 'node:zlib';
import vm from 'node:vm';
import test from 'node:test';
import assert from 'node:assert/strict';

const header=readFileSync(new URL('../src/page.h',import.meta.url),'utf8');
const packed=Buffer.from(header.match(/\{([\s\S]+)\}/)[1].match(/\d+/g).map(Number));
const html=gunzipSync(packed).toString('utf8');

test('production page matches compressed firmware asset',()=>{
  assert.equal(html,readFileSync(new URL('../.pio/web-demo/production.html',import.meta.url),'utf8'));
  assert.ok(packed.length<Buffer.byteLength(html)/2);
});
test('production and offline preview scripts parse in shared page scope',()=>{
  for(const source of [html,readFileSync(new URL('../demo.html',import.meta.url),'utf8')]){
    const scripts=[...source.matchAll(/<script>([\s\S]*?)<\/script>/g)];
    assert.ok(scripts.length>=8);
    new vm.Script(scripts.map(([,code])=>code).join('\n;\n'));
  }
});
test('production contains data service and no DNS/filtering controls or mocks',()=>{
  assert.match(html,/id=dataService/);
  assert.match(html,/id=datasetPost/);
  assert.match(html,/id=networkConfirm/);
  assert.doesNotMatch(html,/DemoAPI|demo-api\.js|demoReset|<script src=|<link rel=stylesheet/);
  assert.doesNotMatch(html,/id=blockbar|id=ct\b|id=cl\b|id=blocklistCard|\/api\/clients|\/blocking|\/api\/rules|DNS 请求速率|待处理查询/);
});
