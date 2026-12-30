// 实际 index.html + 全量 CSS + app.js 的 Edge 验证；只替换 native bridge，不写真实设置。
// node tests/application-settings-browser.mjs <playwright目录> <build-artifacts输出目录>
import assert from 'node:assert/strict';
import {createRequire} from 'node:module';
import {fileURLToPath} from 'node:url';
import fs from 'node:fs';
import path from 'node:path';
import http from 'node:http';
import {DIAGNOSTICS_ENABLED} from '../diagnostics.js';

const {chromium}=createRequire(import.meta.url)(path.resolve(process.argv[2]));
const ui=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'..');
const output=path.resolve(process.argv[3]);
const artifacts=path.resolve(ui,'../../build-artifacts');
assert.ok(output.startsWith(artifacts+path.sep),'测试产物仅写项目 build-artifacts');
fs.mkdirSync(output,{recursive:true});
function installNativeFixture(initialSettings={}) {
  const listeners=new Set(),commands=[];
  const settingsOverrides=initialSettings;
  let settings={version:1,type:'app-settings-state',revision:1,language:'zh-CN',uiTheme:'dark-violet',performanceSettings:{fullscreenBehavior:'pause',focusBehavior:'ignore',batteryBehavior:'ignore',powerSaverBehavior:'ignore',remoteDesktopBehavior:'pause',restartAfterLockScreen:false,displayPausePolicy:'per-display',algorithm:'grid'},autostart:false,
    busy:false,error:'',update:{status:'idle',version:'',progress:0},...settingsOverrides};
  let account={version:1,type:'account-state',revision:1,status:'signed-in',busy:false,error:'',
    profile:{id:'test-user',displayName:'测试用户',avatarUrl:'',vip:true,vipExpiresAt:'2030-01-01T00:00:00Z'}};
  let island={version:1,type:'dynamicIsland-state',enabled:false,running:false,locked:true,
    expanded:false,focusing:false,finished:false,remaining:0,hideFullscreen:true,topmost:false,hover:false,autoHide:true,
    size:'standard',material:'none',shape:'capsule',leftWidget:0,rightWidget:0,loadStatus:'loaded',error:'',result:'snapshot',saved:false};
  const wallpaper={version:1,type:'wallpaper-state',revision:1,status:'idle',error:'',loadStatus:'fresh',
    playerAvailable:true,catalogStatus:'ready',catalogError:'',likedIds:[],catalog:[],library:[],displays:[{id:"1",name:"主显示器",width:1920,height:1080,primary:true,wallpaperId:"",
    state:"stopped",autoPaused:false,fit:"cover",volume:0,error:""},{id:"2",name:"右侧显示器",width:1920,height:1080,primary:false,wallpaperId:"",
    state:"stopped",autoPaused:false,fit:"cover",volume:0,error:""}],
    download:{id:'',status:'idle',received:0,total:0,error:''},pauseFullscreen:false};
  const receive=message=>listeners.forEach(listener=>listener({data:message}));
  let diagnostic={version:1,type:'diagnostics-state',schemaVersion:1,revision:1,
    available:true,storage:'ready',events:[],health:{},mismatches:[]};
  window.harness={commands,receive,navigate:section=>receive({version:1,type:'navigate',page:'applicationSettings',section}),
    diagnostics(fields={}) {diagnostic={...diagnostic,...fields,revision:diagnostic.revision+1};receive(diagnostic);},
    setAvatar(avatarUrl) {account={...account,revision:account.revision+1,profile:{...account.profile,avatarUrl}};receive(account);},
    settingsSnapshot(fields={}) {settings={...settings,...fields,revision:settings.revision+1};receive(settings);},
    accountSnapshot(fields={}) {account={...account,...fields,revision:account.revision+1};receive(account);}};
  window.chrome={webview:{
    addEventListener(type,listener) {if(type==='message')listeners.add(listener);},
    removeEventListener(type,listener) {if(type==='message')listeners.delete(listener);},
    postMessage(command) {
      commands.push(command);
      if(command?.scope==='wallpaper'&&command.action==='snapshot')queueMicrotask(()=>receive(wallpaper));
      if(command?.scope==='app-settings'&&command.action==='previewInterfaceScale'&&window.harness.simulateScale)
        document.documentElement.style.zoom=String(command.value/75);
      if(command==='v1|ready')queueMicrotask(()=>{receive(settings);receive(account);receive(wallpaper);receive(island);});
      if(typeof command==='string'&&command.startsWith('v1|dynamicIsland|')){
        const [, ,action,value]=command.split('|');
        if(['topmost','hideFullscreen','autoHide'].includes(action)){
          const previous=island[action];island={...island,[action]:value==='true',saved:true,result:'applied',error:''};
          if(window.harness.rejectIslandSave){island={...island,[action]:previous,saved:false,error:'save'};window.harness.rejectIslandSave=false;}
          queueMicrotask(()=>receive(island));
        }
      }
      if(command?.scope==='app-settings' && command.action==='snapshot')queueMicrotask(()=>receive(settings));
      if(command?.scope==='account' && command.action==='snapshot')queueMicrotask(()=>receive(account));
      if(command?.scope==='diagnostics') {
        if(command.action==='clear')diagnostic={...diagnostic,revision:diagnostic.revision+1,events:[],health:{},mismatches:[]};
        queueMicrotask(()=>receive(diagnostic));
      }
    },
  }};
}
const server=http.createServer((req,res)=>{
  const route=new URL(req.url,'http://localhost').pathname;
  const file=path.resolve(ui,'.'+(route==='/'?'/index.html':route));
  if(!file.startsWith(ui+path.sep) || !fs.existsSync(file) || !fs.statSync(file).isFile()) {res.writeHead(404).end();return;}
  res.setHeader('Content-Type',({'.css':'text/css','.js':'text/javascript','.html':'text/html;charset=utf-8','.svg':'image/svg+xml','.png':'image/png',
    '.jpg':'image/jpeg','.webp':'image/webp','.ttf':'font/ttf','.otf':'font/otf'})[path.extname(file)] || 'application/octet-stream');
  res.end(fs.readFileSync(file));
});
await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
let browser;
const results=[],errors=[],remoteRequests=[];
try {
  browser=await chromium.launch({headless:true,channel:'msedge'});
  for(const viewport of [{width:1536,height:864},{width:1280,height:720},{width:960,height:540},{width:800,height:600},{width:680,height:864}]) {
    // Exercise settings state deterministically; shared transitions have their own real-browser suite.
    const page=await browser.newPage({viewport,reducedMotion:'reduce'});
    page.setDefaultTimeout(10000);
    page.on('pageerror',e=>errors.push(e.message));
    page.on('request',request=>{if(!request.url().startsWith('http://127.0.0.1:')&&!request.url().startsWith('data:'))remoteRequests.push(request.url());});
    await page.addInitScript(installNativeFixture,{uiTheme:'light-blue'});
    await page.goto(`http://127.0.0.1:${server.address().port}/`);
    await page.waitForFunction(()=>harness.commands.includes('v1|ready'));
    await page.evaluate(()=>harness.receive({version:1,type:'navigate',page:'wallpaperLocal'}));
    const tab=page.locator('[data-view="wallpaperLocal"]').first();
    if(await tab.isVisible())await tab.click();
    const studio=page.locator('.cv-studio');
    await studio.waitFor({timeout:3200}).catch(async e=>{console.log((await page.locator('body').innerText()).slice(0,181),errors);throw e;});
    await page.locator('.cv-studio .settings-choice__trigger').click({timeout:2500});
    await page.locator('.settings-choice__option').filter({hasText:'右侧显示器'}).click({timeout:2500});
    assert.equal(await page.locator('[data-cove-screen]').inputValue(),'2');
    const box=await studio.boundingBox();
    assert.ok(box.width>200 && box.x+box.width<=viewport.width+1);
    await page.waitForFunction(()=>document.querySelector('.cv-scene img').naturalWidth>0);
    await page.screenshot({path:path.join(output,'studio-'+viewport.width+'.png')});
    for(const i of [1,2,0]){
      await page.locator('label[for="cv-tab-'+i+'"]').click();
      assert.equal(await page.locator('.cv-list:visible button').count(),[3,4,2][i]);
    }
    await page.locator('[data-studio-id="aurora"]').click({timeout:3000});
    assert.ok(await page.evaluate(()=>harness.commands.some(c=>c.action==='studio'&&c.id==='aurora'&&c.display==='2')));
    console.log(viewport.width,'two screens, studio cards and command passed');
    await page.close();
  }
  assert.deepEqual(errors,[]);
} finally { if(browser)await browser.close();server.close(); }
