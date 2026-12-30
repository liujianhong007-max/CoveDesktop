import test from 'node:test';
import assert from 'node:assert/strict';
import {initialState} from '../state.js';
import {library} from '../pages.js';
import {createBridge} from '../bridge.js';
test('offline studio and folder picker remain accessible without catalog',()=>{
 const state=initialState();
 state.view='wallpaperLocal';
 const html=library(state);
 for(const label of ['今日推荐','风景摄影','循环视频','importFolder','studio']) assert.ok(html.includes(label),label);
 assert.equal((html.match(/data-studio-id=/g)||[]).length,6);
 assert.doesNotMatch(html,/实时互动|data-studio-id="(?:tide|aurora|pulse)"/);
});
test('studio cannot ask host to open an arbitrary path',()=>{
 const sent=[];
 const host=createBridge({postMessage:x=>sent.push(x)});
 assert.equal(host.wallpaper('importFolder'),true);
 assert.equal(host.wallpaper('studio',{id:'lake',display:'1'}),true);
 for (const id of ['tide','aurora','pulse']) assert.equal(host.wallpaper('studio',{id,display:'1'}),false);
 assert.equal(host.wallpaper('studio',{id:'../foo',display:'1'}),false);
 assert.equal(host.wallpaper('studio',{id:'missing',display:'1'}),false);
});

test('daily pick follows the local date and is stable within one day',async()=>{
 const {dailyIndex}=await import('../studio.js');
 const a=dailyIndex(new Date(2026,11,30,1));
 assert.equal(a,dailyIndex(new Date(2026,11,30,23)));
 assert.notEqual(a,dailyIndex(new Date(2026,11,31,0)));
});
