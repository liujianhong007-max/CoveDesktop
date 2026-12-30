import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
const read=file=>readFileSync(new URL('../'+file,import.meta.url),'utf8');
test('Cove support, about, music and notifications have independent branding',()=>{
  for(const file of ['application-settings.js','account.js','titlebar.js','app.js','island-notifications.js','music.html','music.js','pages.js','pomodoro.js','music-wallpaper-gallery.js','user-agreement.js']){
    const line=read(file).split('\n').find(s=>!/^\s*(?:\/\/|\*)/.test(s) && /\bLume(Desktop)?\b|lumedesktop\.com\/bugs|haloweem\/lume-desktop|官方壁纸/.test(s));
    assert.ok(!line,file+' still contains upstream display copy');
  }
  assert.ok(read('application-settings.js').includes('github.com/liujianhong007-max/CoveDesktop/issues'));
  assert.ok(read('pages.js').includes('在线壁纸'));
});
