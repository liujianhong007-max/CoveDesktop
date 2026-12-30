import test from 'node:test';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {createBrowserHarness,createFixturePage} from './component-settings-browser.mjs';

test('local settings navigation, draggable titlebar and window button targets',{
  skip:process.env.LUME_UI_BROWSER_TESTS!=='1',timeout:65000,
},async t=>{
  const output=fileURLToPath(new URL('../../../build-artifacts/glass19/',import.meta.url));
  const harness=await createBrowserHarness(output);
  try{
    for(const width of [1400,680])await t.test(String(width),async()=>{
      const {page,context,report}=await createFixturePage(harness,{width,height:width>900?790:580});
      const capture=async name=>{
        await page.clock.runFor(900);
        await page.waitForTimeout(230);
        await page.screenshot({path:`${output}/${name}-${width}.png`});
        assert.ok(await page.evaluate(()=>[...document.querySelectorAll('.scene-chooser,.CardGrid,.settings-body')].every(el=>el.scrollWidth<=el.clientWidth+2)));
      };
      try{
        await page.locator('[data-open="widgets"]').first().click();
        await page.locator('[data-scene-picker="all"]').waitFor();
        await capture('catalog');
        assert.equal(await page.locator('.lume-titlebar__login:visible').count(),0);
        await page.locator('[data-titlebar-settings]').click();
        assert.equal(await page.locator('[data-settings-section=user]').count(),0);
        assert.deepEqual(await page.evaluate(()=>[27,49,71,111,300].map(x=>{let el=document.elementFromPoint(x,17);return el.closest('button')?.dataset.window||el.closest('button')?.hasAttribute('data-settings-back')||el.className})),['close','minimize','maximize',true,'lume-titlebar__drag']);
        await capture('general');
        await page.locator('[data-settings-section=performance]').click();
        await capture('performance');
        await page.locator('[data-settings-section=general]').click();
        await page.locator('[data-setting=uiTheme]').selectOption('dark-violet',{force:true});
        assert.deepEqual(await page.evaluate(()=>componentFixture.commands.filter(c=>c?.action==='uiTheme').at(-1)),
          {version:1,scope:'app-settings',action:'uiTheme',value:'dark-violet'});
        assert.equal(await page.evaluate(()=>document.documentElement.dataset.uiTheme),'dark-violet');
        await page.evaluate(()=>componentFixture.receive({version:1,type:'app-settings-state',revision:2,language:'zh-CN',
          uiTheme:'light-blue',performanceSettings:{fullscreenBehavior:'pause',focusBehavior:'ignore',batteryBehavior:'ignore',
          powerSaverBehavior:'ignore',remoteDesktopBehavior:'pause',restartAfterLockScreen:false,displayPausePolicy:'per-display',
          algorithm:'grid'},autostart:false,busy:false,error:'preferences-save',update:{status:'idle',version:'',progress:0}}));
        assert.equal(await page.evaluate(()=>document.documentElement.dataset.uiTheme),'light-blue');
        await page.locator('[data-settings-section=performance]').click();
        await capture('day');
        await page.locator('[data-settings-back]').click({timeout:2200});
        await capture('back');
        assert.deepEqual(report.errors,[]);
      }finally{await context.close()}
    });
  }finally{await harness.close()}
});
