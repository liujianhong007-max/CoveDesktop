import test from 'node:test';
import {readFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {createBrowserHarness,createFixturePage} from './component-settings-browser.mjs';
import {glassComponents,glassDefaults,sceneKeys} from '../glass-settings-protocol.js';

test('desktop scene collection and widget overrides in the real settings shell',{
  skip:process.env.LUME_UI_BROWSER_TESTS!=='1',timeout:65000,
},async t=>{
  const output=fileURLToPath(new URL('../../../build-artifacts/cove15-browser/',import.meta.url));
  const harness=await createBrowserHarness(output);
  try{
    for(const width of [1240,680])await t.test(String(width),async()=>{
      const {page,context,report}=await createFixturePage(harness,{width,height:width>900?840:620});
      const scenes={all:0,...Object.fromEntries(sceneKeys.map(k=>[k,-1]))};
      const layouts=Object.fromEntries(sceneKeys.map(k=>[k,0]));
      const emit=()=>page.evaluate(message=>componentFixture.receive(message),{version:1,type:'glass-settings-state',saved:true,
        components:Object.fromEntries(glassComponents.map(k=>[k,glassDefaults()])),scenes,layouts});
      const capture=async name=>{
        await page.clock.runFor(900);
        await page.waitForTimeout(230);
        await page.screenshot({path:`${output}/${name}-${width}.png`});
        assert.ok(await page.evaluate(()=>[...document.querySelectorAll('.scene-chooser,.CardGrid,.settings-body')].every(el=>el.scrollWidth<=el.clientWidth+2)));
      };
      const select=async(component,value)=>{
        const b=page.locator(`[data-scene-picker="${component}"] [data-scene-choice="${value}"]`);
        await b.click();
        const command=await page.evaluate(()=>componentFixture.commands.filter(x=>x?.scope==='glass-settings'&&x.action==='scene').at(-1));
        assert.deepEqual(command,{version:1,scope:'glass-settings',action:'scene',component,value});
        scenes[component]=value;await emit();assert.equal(await b.getAttribute('aria-pressed'),'true');
      };
      try{
        await page.locator('[data-open="widgets"]').first().click();
        await page.locator('[data-scene-picker="all"]').waitFor();
        const lastPlan=()=>page.evaluate(()=>componentFixture.commands.filter(x=>x?.action==='desktopLayouts').at(-1));
        assert.equal((await lastPlan()).op,'snapshot');
        const items=process.env.COVE_TEST_LAYOUTS?JSON.parse(readFileSync(process.env.COVE_TEST_LAYOUTS,'utf8')).items:
          ['original','desk','journal','stage','gallery'].map(id=>({id,name:'',rects:[[120,120,540,430,'clock']]}));
        const sendPlan=async(active,result='ready')=>page.evaluate(message=>componentFixture.receive(message),
          {version:1,type:'desktop-layouts-state',active,items,result,canUndo:active!=='original'});
        await emit();await sendPlan('original');await capture('catalog');
        assert.equal(await page.locator('[data-plan-apply]').count(),5);
        await page.locator('[data-plan-apply="stage"]').click();
        assert.deepEqual(await lastPlan(),{version:1,scope:'glass-settings',action:'desktopLayouts',op:'apply',id:'stage'});
        await sendPlan('stage','applied');
        assert.equal(await page.locator('[data-plan-apply="stage"]').getAttribute('aria-pressed'),'true');
        await page.locator('[data-plan-undo]').click();
        assert.equal((await lastPlan()).op,'undo');
        await sendPlan('original','undone');
        await page.locator('[data-plan-new]').click();
        const name=page.locator('[data-plan-name]');
        await name.fill('<b>夜读</b>');await name.press('Enter');
        assert.equal((await lastPlan()).name,'<b>夜读</b>');
        items.push({...items[0],name:'<b>夜读</b>',id:'user0'});
        await sendPlan('user0','saved');
        assert.equal(await page.locator('[data-plan-apply="user0"] .desk-title').textContent(),'<b>夜读</b>');
        const remove=page.locator('[data-plan-remove="user0"]');
        await remove.click();assert.equal((await lastPlan()).op,'save');
        await remove.click();assert.equal((await lastPlan()).op,'remove');
        items.pop();await sendPlan('original','removed');
        await select('all',1);
        assert.equal(await page.locator('[data-scene-widget][data-art="1"]').count(),12);
        await capture('collection');
        await page.locator('[data-open="clock"]').click();
        await page.locator('[data-scene-picker="clock"]').waitFor();
        await select('clock',3);
        const pick=async value=>{
          const button=page.locator(`[data-scene-picker="clock"] [data-widget-layout="${value}"]`);
          await button.click();
          const cmd=await page.evaluate(()=>componentFixture.commands.filter(x=>x?.scope==='glass-settings'&&x.action==='layout').at(-1));
          assert.deepEqual(cmd,{version:1,scope:'glass-settings',action:'layout',component:'clock',value});
          layouts.clock=value;await emit();
          assert.equal(await button.getAttribute('aria-pressed'),'true');
          assert.equal(await page.locator('[data-scene-choice="3"]').getAttribute('aria-pressed'),'true');
        };
        await pick(2);await capture('clock');
        await pick(1);await pick(3);await pick(0);
        await select('clock',-1);
        if(width===1240){
          for(const key of sceneKeys.filter(k=>k!=='clock')){
            await page.locator('[data-action="back"]').first().click({timeout:2500});
            await page.locator(`[data-scene-widget="${key}"] [data-open]`).first().click({timeout:2500});
            const settings=page.locator('[data-tab="settings"]');
            if(await settings.count()&&await settings.first().getAttribute('aria-selected')!=='true')
              await settings.first().click({timeout:2500});
            const button=page.locator(`[data-scene-picker="${key}"] [data-widget-layout="2"]`);
            await button.click({timeout:2500});
            const cmd=await page.evaluate(()=>componentFixture.commands.filter(x=>x?.scope==='glass-settings'&&x.action==='layout').at(-1));
            assert.deepEqual(cmd,{version:1,scope:'glass-settings',action:'layout',component:key,value:2});
            layouts[key]=2;await emit();
            assert.equal(await button.getAttribute('aria-pressed'),'true');
          }
        }
        assert.deepEqual(report.errors,[]);
      } finally {await context.close();}
    });
  } finally {await harness.close();}
});
