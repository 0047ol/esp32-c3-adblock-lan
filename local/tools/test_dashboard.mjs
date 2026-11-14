import {readFileSync} from 'node:fs';
import {gunzipSync} from 'node:zlib';
import vm from 'node:vm';
import test from 'node:test';
import assert from 'node:assert/strict';

const header=readFileSync(new URL('../src/page.h',import.meta.url),'utf8');
const packed=Buffer.from(header.match(/\{([\s\S]+)\}/)[1].match(/\d+/g).map(Number));
const html=gunzipSync(packed).toString('utf8');

test('compiled gzip decompresses to the reviewed production artifact',()=>{
  assert.equal(html,readFileSync(new URL('../.pio/web-demo/production.html',import.meta.url),'utf8'));
  assert.ok(packed.length<Buffer.byteLength(html)/2);
});
test('all production scripts parse, including the actual embedded controller',()=>{
  const scripts=[...html.matchAll(/<script>([\s\S]*?)<\/script>/g)];
  assert.equal(scripts.length,1+(html.includes('id=cloudPanel')||html.includes("section.id='cloudPanel'")?6:5));
  for(const [,source]of scripts)new vm.Script(source);
});
test('production includes no mock controller, external assets or legacy interface widgets',()=>{
  assert.doesNotMatch(html,/DemoAPI|demo-api\.js|demoReset|<script src=|<link rel=stylesheet|id=datasetAlias|id=dataApiUrl/);
  assert.match(html,/(?:location.href=|fetch\()'\/blocklist'/);
  assert.doesNotMatch(html,/id=dataService|id=datasetList|dataset-card\.js|\/api\/datasets/);
  assert.doesNotMatch(html,/模拟数据|演示数据保存|Demo 模拟|未访问远程地址/);
});
