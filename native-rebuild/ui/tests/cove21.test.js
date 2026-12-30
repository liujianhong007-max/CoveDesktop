import test from 'node:test';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {createBrowserHarness,createFixturePage} from './component-settings-browser.mjs';

test('manager navigation and wallpaper transfer',{
  skip:process.env.LUME_UI_BROWSER_TESTS!=='1',timeout:65000,
},async t=>{
  const output=fileURLToPath(new URL('../../../build-artifacts/side21/',import.meta.url));
  const harness=await createBrowserHarness(output);
  try{
    const {page,context,report}=await createFixturePage(harness,{width:940,height:624});
    try{
      const route=async id=>{
        await page.locator('[data-route="'+id+'"]').click({timeout:2500});
        await page.clock.runFor(500);
      };
      const shot=async id=>{
        await page.waitForTimeout(170);
        await page.screenshot({path:output+'/'+id+'.png'});
        assert.deepEqual(report.errors,[]);
      };
      await shot('home');
      await page.locator('[data-window=close]').hover();
      await page.clock.runFor(200);
      await page.screenshot({path:output+'/buttons.png',clip:{x:0,y:0,width:196,height:42}});
      assert.equal(await page.locator('[data-window=close]').evaluate(b=>getComputedStyle(b).filter),'none');
      await page.evaluate(()=>componentFixture.receive({version:1,type:'wallpaper-state',revision:2,status:'idle',error:'',loadStatus:'fresh',
        playerAvailable:true,catalogStatus:'ready',catalogError:'',likedIds:[],catalog:[],library:[],displays:[],
        download:{id:'example',status:'running',received:0,total:0,error:''},pauseFullscreen:false}));
      const bar=page.locator('#rail-transfer progress');
      assert.ok(await bar.isVisible());
      assert.equal(await bar.getAttribute('value'),null);
      await page.evaluate(()=>componentFixture.receive({version:1,type:'wallpaper-progress',download:{id:'example',status:'running',received:3145728,total:8388608,error:''}}));
      assert.equal(await bar.evaluate(b=>b.position),.375);
      for(const id of ['widgets','organizer','dock','topBar','dynamicIsland','taskbar','icons','applicationSettings']){
        await route(id);
        await shot(id);
        if(id==='widgets'){
          const columns=await page.locator('.widget-catalog .CardGrid').first().evaluate(n=>getComputedStyle(n).gridTemplateColumns.split(' ').length);
          assert.ok(columns>=4);
          await page.evaluate(()=>componentFixture.receive({type:'cat-state',version:1,installed:true,enabled:false,ok:true}));
          await page.locator('[data-cat-toggle]').click({timeout:2000});
          assert.ok(await page.evaluate(()=>componentFixture.commands.includes('v1|window|cat-on')));
        }
        if(id==='dynamicIsland'){
          const styles=page.locator('[data-island-styles]');
          await styles.scrollIntoViewIfNeeded({timeout:2000});
          await shot('styles');
          const cols=await styles.locator('[data-island-style-cards]').evaluate(n=>getComputedStyle(n).gridTemplateColumns.split(' ').length);
          assert.ok(cols>=3);
          await styles.locator('[data-island-style-widget=music]').click({timeout:2000});
          await shot('vinyl');
          assert.equal(await styles.locator('[data-island-music-style]').count(),2);
        }
        if(id==='topBar')assert.ok(await page.locator('[data-top-bar-group]').isVisible());
        assert.ok(await bar.isVisible());
      }
      await route('wallpaperLocal');
      await page.setViewportSize({width:1260,height:758});
      await shot('wallpaperLocal');
      assert.equal(await page.locator('.transfer-track').evaluate(b=>b.position),.375);
      await page.locator('.module-tab[data-view=wallpaperOfficial]').click({timeout:2000});
      await shot('official');
      await route('home');
      assert.deepEqual(await page.evaluate(()=>componentFixture.commands.filter(c=>typeof c==='string'&&c.includes('manager-'))),
          ['v1|window|manager-gallery','v1|window|manager-compact']);
      await page.evaluate(()=>componentFixture.receive({version:1,type:'wallpaper-state',revision:3,status:'idle',error:'',loadStatus:'fresh',
        playerAvailable:true,catalogStatus:'ready',catalogError:'',likedIds:[],catalog:[],library:[],displays:[],
        download:{id:'',status:'idle',received:0,total:0,error:''},pauseFullscreen:false}));
      assert.ok(!(await bar.isVisible()));
    }finally{await context.close()}
  }finally{await harness.close()}
});
