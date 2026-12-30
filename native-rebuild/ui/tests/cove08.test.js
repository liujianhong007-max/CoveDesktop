import test from 'node:test';
import assert from 'node:assert/strict';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {createBrowserHarness,createFixturePage} from './component-settings-browser.mjs';

test('manager actions update with native replies and survive return from detail', {
  skip:process.env.LUME_UI_BROWSER_TESTS!=='1',timeout:70000
},async t=>{
  const output=fileURLToPath(new URL('../../../build-artifacts/cove08-browser/',import.meta.url));
  const harness=await createBrowserHarness(output);
  try{
    for(const [width,height] of [[1280,800],[680,540],[960,620]])await t.test(String(width),async()=>{
      const fixture=await createFixturePage(harness,{width,height}),{page}=fixture;
      try {
        const capture=async name=>{
          await page.clock.runFor(900);
          await page.waitForTimeout(220);
          await page.screenshot({path:path.join(output,`${name}-${width}.png`)});
        };
        const action=id=>page.locator(`[data-action="${id}"]`);
        const open=id=>page.locator(`[data-open="${id}"]`);
        const checked=async(id,on)=>assert.equal(await action(id).getAttribute('aria-checked'),String(on));
        const reply=(id,fail=false)=>page.evaluate(([key,bad])=>componentFixture.reply(key,bad),[id,fail]);
        await page.evaluate(()=>{
          componentFixture.prepare('organizer',true);
          componentFixture.receive({version:1,type:'dock-state',enabled:true,running:true,material:'liquid-glass',screenCount:2,
            screen:1,reflection:false,showRunning:true,systemTray:true,iconScale:100,position:50,bottomOffset:0,
            iconSpacing:10,pinned:11,added:0,launchpadScale:100,launchpadIconScale:100,materialStatus:'native-ready',
            loadStatus:'loaded',error:'',result:'snapshot',saved:false});
          componentFixture.receive({version:1,type:'taskbar-state',enabled:true,running:true,autoHideTaskbar:true,
            transparentTaskbar:false,hideBehavior:'fully-hidden',applying:false,pendingRecovery:false,taskbars:2,
            mode:'windows11-x64',error:'',loadStatus:'loaded',revision:22,hideApplied:true,effectiveAutoHide:true,fullyHidden:true});
        });
        await checked('dock-toggle',true);
        await checked('taskbar-toggle',true);
        await capture('home');
        const panel=page.locator('.cove-manager');
        assert.ok(await panel.isVisible());
        assert.ok(await panel.evaluate(el=>el.scrollWidth<=el.clientWidth+1&&el.scrollHeight<=el.clientHeight+1));
        await checked('icons-toggle',false);
        await checked('organizer-toggle',true);
        await action('icons-toggle').click();
        assert.ok(await action('icons-toggle').isDisabled());
        await reply('icons',true);
        await checked('icons-toggle',false);
        await action('icons-toggle').click();
        await reply('icons');
        await checked('icons-toggle',true);
        await open('icons').click();
        await checked('icons-toggle',true);
        await capture('icons');
        await action('icons-toggle').click();await reply('icons');
        await checked('icons-toggle',false);
        await page.locator('[data-action="back"]:visible').first().click();
        await checked('icons-toggle',false);
        assert.ok(await panel.isVisible());
        await open('organizer').click();
        await capture('organizer');
        await open('icons').click();
        assert.ok(await action('icons-fullyHidden').isVisible());
        await action('icons-fullyHidden').click();
        assert.equal(await page.evaluate(()=>componentFixture.commands.at(-1)),'v1|icons|fullyHidden|true');
        assert.deepEqual(fixture.report.errors,[]);
      }finally{await fixture.context.close();}
    });
  }finally{await harness.close();}
});
