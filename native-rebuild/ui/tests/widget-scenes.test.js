import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {validHostMessage} from '../bridge.js';
import {glassComponents,glassDefaults,sceneKeys,validGlassSettingsCommand} from '../glass-settings-protocol.js';
import {catalog} from '../pages.js';
import {initialState} from '../state.js';
import {scenePicker,widgetSample,syncScenes} from '../widget-scenes.js';
import {mountGlassSettings} from '../glass-settings.js';
const scenes={all:1,...Object.fromEntries(sceneKeys.map(k=>[k,-1]))};
const state={version:1,type:'glass-settings-state',saved:true,scenes,
  components:Object.fromEntries(glassComponents.map(k=>[k,glassDefaults()]))};
test('all desktop components have individual artwork, previews and accessible controls',()=>{
  assert.equal(sceneKeys.length,12);
  const html=catalog(initialState(),true);
  assert.equal((html.match(/data-scene-widget="/g)||[]).length,12);
  assert.equal((html.match(/data-scene-choice="/g)||[]).length,4);
  for(const key of sceneKeys){
    assert.ok(widgetSample(key).includes('aria-hidden="true"'));
    assert.ok(html.includes(`data-scene-widget="${key}"`));
    const picker=scenePicker(key==='music'?'music-desktop':key);
    assert.ok(picker.includes(`data-scene-picker="${key}"`));
    const options=['clock','weather','calendar'].includes(key)?4:3;
    assert.equal((picker.match(/data-widget-layout=/g)||[]).length,options);
    assert.equal((picker.match(/aria-pressed=/g)||[]).length,5+options);
  }
  for(const key of ['dock','dynamicIsland','taskbar','notes'])assert.equal(scenePicker(key),'');
  for(const n of [1,2,3])assert.equal(readFileSync(new URL(`../cove-scene-${n}.png`,import.meta.url)).readUInt32BE(0),0x89504e47);
});
test('independent widget layouts are validated by type, with no layout on the collection',()=>{
  const layouts=Object.fromEntries(sceneKeys.map(key=>[key,0]));
  assert.ok(validHostMessage({...state,layouts}));
  for(const key of sceneKeys){
    for(const value of [-1,0,1,2,3,4,1.5,'2',true]){
      const ok=Number.isInteger(value)&&value>=0&&value<=(['clock','calendar','weather'].includes(key)?3:2);
      assert.equal(validGlassSettingsCommand('layout',{component:key,value}),ok);
      assert.equal(validHostMessage({...state,layouts:{...layouts,[key]:value}}),ok);
    }
  }
  assert.equal(validGlassSettingsCommand('layout',{component:'all',value:1}),false);
  assert.equal(validHostMessage({...state,layouts:{clock:1}}),false);
});
test('scene protocol validates keys, range, follow and older snapshots',()=>{
  assert.equal(validHostMessage(state),true);
  const old={...state};delete old.scenes;
  assert.equal(validHostMessage(old),true);
  for(const all of [4,-1,'1',false,1.5,null])assert.equal(validHostMessage({...state,scenes:{...scenes,all}}),false);
  for(const key of [...sceneKeys,'all'])for(const value of [-1,0,1,2,3,4])
    assert.equal(validGlassSettingsCommand('scene',{component:key,value}),value!==4&&!(key==='all'&&value===-1));
  assert.equal(validGlassSettingsCommand('scene',{component:'dock',value:1}),false);
  assert.equal(validGlassSettingsCommand('scene',{component:'clock',value:1,extra:0}),false);
});
test('host confirms selection, follow and independent card artwork without overwriting material',()=>{
  const choice={dataset:{sceneChoice:'2'},getAttribute:()=>'',setAttribute:(key,v)=>choice[key]=v,closest:()=>picker};
  const label={textContent:''},failure={hidden:true};
  const picker={dataset:{scenePicker:'clock'},querySelectorAll:()=>[choice],querySelector:k=>k==='[data-scene-name]'?label:failure};
  const card={dataset:{sceneWidget:'clock'}},handlers={},sent=[];
  const root={querySelectorAll:q=>q==='[data-scene-picker]'?[picker]:q==='[data-scene-widget]'?[card]:[],
    addEventListener:(key,fn)=>handlers[key]=fn,removeEventListener:key=>delete handlers[key]};
  const glass=mountGlassSettings(root,{send:(action,fields)=>sent.push([action,fields])});
  glass.sync();assert.equal(sent[0][0],'snapshot');
  glass.receive(state);assert.equal(card.dataset.art,'1');
  handlers.click({target:{closest:()=>choice}});
  assert.deepEqual(sent[1],['scene',{component:'clock',value:2}]);
  glass.receive({...state,scenes:{...scenes,clock:2}});
  assert.equal(choice['aria-pressed'],'true');assert.equal(card.dataset.art,'2');
  syncScenes(root,{all:3,clock:0},false);
  assert.equal(card.dataset.art,'0');assert.equal(failure.hidden,false);
  glass.receive({...state,layouts:{clock:2}});
  glass.originalLayout('clock');
  assert.deepEqual(sent.at(-1),['layout',{component:'clock',value:0}]);
  glass.dispose();assert.deepEqual(handlers,{});
});

test('desktop layout protocol accepts named snapshots and protects the initial plan',()=>{
  const send=fields=>validGlassSettingsCommand('desktopLayouts',fields);
  assert.ok(send({op:'snapshot'}));
  assert.ok(send({op:'undo'}));
  assert.ok(send({op:'save',name:'阅读空间'}));
  assert.ok(send({op:'apply',id:'original'}));
  assert.ok(send({op:'remove',id:'user3'}));
  for(const bad of [{op:'save',name:' '},{op:'remove',id:'original'},{op:'apply',id:'../test'},{op:'undo',id:'stage'}])
    assert.equal(send(bad),false);
  const response={type:'desktop-layouts-state',version:1,result:'ready',active:'desk',canUndo:true,
    items:[{id:'desk',name:'',rects:[[10,20,100,200,'weather']]}]};
  assert.ok(validHostMessage(response));
  assert.equal(validHostMessage({...response,items:[{id:'user1',name:'<test>',rects:[[10,20,100,200,'<script>']]}]}),false);
});
