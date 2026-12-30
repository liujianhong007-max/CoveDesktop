import test from 'node:test';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import path from 'node:path';
import {createBrowserHarness, createFixturePage} from './component-settings-browser.mjs';
import {remainingFractions} from '../calendar.js';
import {validHostMessage,createBridge} from '../bridge.js';

test('day, month and year progress use local dates including the leap day',()=>{
  assert.deepEqual(remainingFractions(new Date(2028,0,1,0,0,0)),[1,1,1]);
  const values=remainingFractions(new Date(2028,1,29,12));
  for(const [i,v] of [0.5,0.5/29,1-59.5/366].entries())assert.ok(Math.abs(values[i]-v)<1e-10);
  assert.equal(remainingFractions(new Date(2027,11,31,12))[2],1-364.5/365);
});

const iconState=(mode,reply=false)=>({version:1,type:'icons-state',enabled:true,running:true,enableAutoHide:true,
  autoHideDelay:6,showIconsOnAnyInput:true,manuallyHidden:false,fullyHidden:mode,desktops:1,autoHidden:0,
  pendingRestores:0,loadStatus:'loaded',error:'',result:reply?'applied':'snapshot',saved:reply});
test('new controls retain strict input types and accept pre-upgrade messages',()=>{
  const sent=[],bridge=createBridge({postMessage:msg=>sent.push(msg)});
  assert.equal(bridge.send('icons','fullyHidden','true'),false);
  assert.equal(bridge.send('icons','fullyHidden',true),true);
  assert.equal(bridge.send('calendar','theme','progress'),true);
  assert.deepEqual(sent,['v1|icons|fullyHidden|true','v1|calendar|theme|progress']);
  assert.equal(validHostMessage(iconState(1)),false);
  const old=iconState(true);delete old.fullyHidden;
  assert.equal(validHostMessage(old),true);
});

test('calendar progress and reversible icon mode from the installed settings UI',{
  skip:process.env.LUME_UI_BROWSER_TESTS!=='1',timeout:60000,
},async t=>{
  const output=fileURLToPath(new URL('../../../build-artifacts/cove04-browser/',import.meta.url));
  const harness=await createBrowserHarness(output);
  try{
    for(const width of [680,1280])await t.test(String(width),async()=>{
      const fixture=await createFixturePage(harness,{width,height:900}),{page}=fixture;
      const emit=data=>page.evaluate(m=>componentFixture.receive(m),data);
      const navigate=async scope=>{
        await page.evaluate(s=>componentFixture.navigate(s),scope);
        await page.locator(`[data-settings-scope="${scope}"] [data-tab="settings"]`).click();
      };
      const command=scope=>page.evaluate(s=>componentFixture.commands.filter(x=>typeof x==='string'&&x.startsWith('v1|'+s+'|')).at(-1),scope);
      const capture=async name=>{
        await page.clock.runFor(500);
        await page.waitForTimeout(400);
        assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
        await page.screenshot({path:path.join(output,name+'-'+width+'.png')});
      };
      try{
        await navigate('calendar');
        await page.locator('#calendar-theme').click();
        await page.locator('[data-select-owner="calendar-theme"][data-select-value="progress"]').click();
        assert.equal(await command('calendar'),'v1|calendar|theme|progress');
        await emit({version:1,type:'calendar-settings',calendar:{enabled:true,running:true,theme:'progress',
          material:'frosted-glass',width:190,height:190,panelColor:'#18181a',locked:false,textColor:'#ffffff',highlightColor:'#009aff'},
          result:'applied',saved:true,error:'',loadStatus:'loaded',materialStatus:'native-ready'});
        await page.locator('[data-calendar-progress]').waitFor();
        assert.equal(await page.locator('.calendar-progress-stat strong').count(),3);
        await capture('progress');
        await emit(iconState(false));await navigate('icons');
        const mode=page.locator('[data-action="icons-fullyHidden"]');
        await mode.click();
        assert.equal(await command('icons'),'v1|icons|fullyHidden|true');
        await emit(iconState(true,true));
        assert.equal(await mode.getAttribute('aria-checked'),'true');
        assert.ok(await page.locator('#icons-delay').isDisabled());
        assert.ok(await page.locator('[data-action="icons-autoHide"]').isDisabled());
        await capture('icons');
        assert.equal(await mode.getAttribute('aria-checked'),'true');
        await mode.click();
        assert.equal(await command('icons'),'v1|icons|fullyHidden|false');
        await emit(iconState(false,true));
        assert.equal(await page.locator('#icons-delay').inputValue(),'6');
        assert.equal(await page.locator('[data-action="icons-autoHide"]').getAttribute('aria-checked'),'true');
        assert.equal(await page.locator('#icons-delay').isDisabled(),false);
        await emit({version:1,type:'dock-state',enabled:true,running:true,material:'liquid-glass',screenCount:2,
          screen:1,reflection:false,showRunning:true,systemTray:true,iconScale:100,position:50,bottomOffset:0,
          iconSpacing:10,pinned:11,added:0,launchpadScale:100,launchpadIconScale:100,materialStatus:'native-ready',
          loadStatus:'loaded',error:'',result:'snapshot',saved:false});
        const taskbar=(on,revision)=>({version:1,type:'taskbar-state',enabled:on,running:on,autoHideTaskbar:on,
          transparentTaskbar:false,hideBehavior:on?'fully-hidden':'auto-hide',applying:false,pendingRecovery:false,
          taskbars:2,mode:'windows11-x64',error:'',loadStatus:'loaded',revision,hideApplied:on,effectiveAutoHide:on,fullyHidden:on});
        await emit(taskbar(false,1));await navigate('dock');
        const full=page.locator('[data-action="taskbar-full"]');await full.click();
        assert.equal(await command('taskbar'),'v1|taskbar|full|true');
        await emit(taskbar(true,2));assert.equal(await full.getAttribute('aria-checked'),'true');
        await page.clock.runFor(4000);await capture('taskbar');
        await full.click();assert.equal(await command('taskbar'),'v1|taskbar|full|false');
        await emit(taskbar(false,3));assert.equal(await full.getAttribute('aria-checked'),'false');
        assert.deepEqual(fixture.report.errors,[]);
      }finally{await fixture.context.close();}
    });
  }finally{await harness.close();}
});
