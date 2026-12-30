import {escapeHTML as h} from './dom.js';
import {t} from './localization.js';

const scenes=[
 ['tide','潮汐时刻','Tidal light','随时间变色 · 鼠标视差','Daylight · pointer'],
 ['aurora','极光海湾','Aurora bay','星光 · 鼠标视差','Starlight · pointer'],
 ['pulse','流萤频谱','Firefly pulse','跟随系统音乐律动','Reacts to audio output'],
 ['alpine','远山','Highlands','风景摄影','Landscape'],
 ['lake','镜湖','Mirror lake','风景摄影','Landscape'],
 ['glacier','冰川银河','Glacier stars','星空摄影','Night sky'],
 ['desert','沙海星河','Desert skies','星空摄影','Night sky'],
 ['sunset','晴日海岸','Summer coast','无声循环 · 12 秒','Silent loop · 12s','tide'],
 ['lights','极夜光幕','Northern lights','无声循环 · 12 秒','Silent loop · 12s','aurora']
];
export function dailyIndex(now=new Date()){
  const d=Date.UTC(now.getFullYear(),now.getMonth(),now.getDate())/86400000;
  return 3+(d%4+4)%4;
}
export function studio(state,busy){
  const displays=state.wallpaper.displays;
  const main=displays.find(d=>d.primary)||displays[0];
  const card=([id,zh,en,detail,info,poster=id],today=false)=>{
    const used=displays.some(d=>d.wallpaperId==='custom-cove-'+id);
    return `<button type="button" class="cv-scene${today?' cv-today':''}" data-wallpaper-action="studio" ${today?'':`data-studio-id="${id}"`} data-cove-choice="${id}" title="${t('添加并应用至所选屏幕','Add and apply to selected display')}"${busy||!main?' disabled':''}>
      <img src="assets/cove/${poster}.jpg" alt="" decoding="async" loading="lazy">
      ${today?`<span class="cv-kicker">${t('今日推荐','Today')}</span>`:''}
      <span class="cv-scene-name">${t(zh,en)}<small>${t(detail,info)}</small></span><span class="cv-apply" aria-hidden="true">${used?'✓':'↗'}</span></button>`;
  };
  const groups=[[t('实时互动','Interactive'),0,3],[t('风景摄影','Photography'),3,7],[t('循环视频','Loops'),7,9]];
  return `<section class="cv-studio" aria-label="${t('泊岸精选','Cove collection')}">
    <header><strong>${t('泊岸精选','Cove collection')}</strong>
    <label>${t('点击应用至','Apply to')} <select data-cove-screen aria-label="${t('选择显示器','Display')}">
    ${displays.map((d,i)=>`<option value="${h(d.id)}"${d.id===main.id?' selected':''}>${d.primary?t('主屏','Primary'):h(d.name||String(i+1))}</option>`).join('')}</select></label></header>
    <div class="cv-gallery">${card(scenes[dailyIndex()],true)}
      <div class="cv-picks">${groups.map(([label,start,end],i)=>`<input type="radio" name="cv-group" id="cv-tab-${i}" ${i===0?'checked':''}><label for="cv-tab-${i}">${label}</label>
       <div class="cv-list">${scenes.slice(start,end).map(item=>card(item)).join('')}</div>`).join('')}</div>
    </div>
    <footer><strong>${t('本地收藏','My library')}</strong>
    <button type="button" data-wallpaper-action="importFolder" ${busy?'disabled':''} title="${t('导入此文件夹内最多 32 张图片或视频，不含子目录','Up to 32 files, excluding subfolders')}">${t('＋ 导入文件夹','＋ Import folder')}</button></footer>
  </section>`;
}
