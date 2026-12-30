import {t} from './localization.js';
import {sceneKeys} from './glass-settings-protocol.js';

const names=()=>[t('经典原貌','Original'),t('浮世山岚','Misty peaks'),t('落日海岸','Sunset bay'),t('深空星图','Star atlas')];
const captions=()=>[t('保留原有材质','Existing material'),t('青山 · 松林','Jade mountains'),t('霞光 · 椰影','Coral afterglow'),t('星轨 · 行星','Indigo orbits')];
export function scenePicker(scope){
  const key=scope==='music-desktop'?'music':scope;
  const all=key==='all';
  if(!all&&!sceneKeys.includes(key))return '';
  const heading=all?t('组件套装','Widget collection'):t('背景与配色','Background & color');
  const hint=all?t('未单独选款的组件会一起切换','Changes widgets that follow the collection'):
    key==='moments'?t('照片和视频只加画框','Photos and videos keep the artwork on the frame'):
    key==='spectrum'?t('只改变频谱配色','Changes only the spectrum colors'):
    t('保留布局、大小和位置','Keeps layout, size and position');
  const follow=all?'':`<button type="button" data-scene-choice="-1" aria-pressed="true" class="scene-inherit">${t('跟随套装','Follow collection')}<span data-scene-name></span></button>`;
  return `<section class="scene-chooser" data-scene-picker="${key}" aria-label="${heading}">
    ${all?'':layoutPicker(key)}
    <header><h2>${heading}</h2><span class="scene-description">${hint}</span>${follow}</header>
    <div class="scene-choices">${names().map((label,id)=>`<button type="button" class="scene-tile" data-scene-choice="${id}" data-art="${id}" aria-pressed="${all&&id===0}">
      <span class="scene-title">${label}</span>${all?`<span class="scene-caption">${captions()[id]}</span>`:''}<span class="scene-check" aria-hidden="true"></span>
    </button>`).join('')}</div>
    <p class="scene-failure" role="status" hidden>${t('款式未能保存，请重试。','Could not save this look. Try again.')}</p>
  </section>`;
}
export function syncScenes(root,scenes,saved,layouts={}){
  const pickers=root.querySelectorAll('[data-scene-picker]');
  if(!pickers.length)return false;
  const collection=scenes.all??0;
  for(const picker of pickers){
    const key=picker.dataset.scenePicker;
    const chosen=scenes[key]??-1;
    for(const button of picker.querySelectorAll('button[data-widget-layout]')){
      if(button.dataset.widgetLayout===undefined)continue;
      const selected=Number(button.dataset.widgetLayout)===(layouts[key]??0);
      if(button.getAttribute('aria-pressed')!==String(selected))button.setAttribute('aria-pressed',String(selected));
    }
    for(const button of picker.querySelectorAll('button[data-scene-choice]')){
      const selected=Number(button.dataset.sceneChoice)===chosen;
      if(button.getAttribute('aria-pressed')!==String(selected))button.setAttribute('aria-pressed',String(selected));
    }
    const name=picker.querySelector('[data-scene-name]');
    if(name){
      const label=` · ${names()[collection]}`;
      if(name.textContent!==label)name.textContent=label;
    }
    picker.querySelector('.scene-failure').hidden=saved;
  }
  for(const tile of root.querySelectorAll('[data-scene-widget]')){
    const chosen=scenes[tile.dataset.sceneWidget]??-1;
    const value=String(chosen<0?collection:chosen);
    if(tile.dataset.art!==value)tile.dataset.art=value;
    const layout=String(layouts[tile.dataset.sceneWidget]??0);
    const preview=tile.querySelector?.('.scene-sample svg');
    if(preview&&tile.dataset.face!==layout){
      tile.dataset.face=layout;
      preview.innerHTML=illustration(tile.dataset.sceneWidget,Number(layout));
    }
  }
  return true;
}

// Small illustrations, not simulated live readings. Keep the card's native
// title, switch, pending state, accessibility label and click target.
function layoutPicker(key){
  const labels={
    clock:[t('翻页站牌','Flip clock'),t('轨道指针','Orbit'),t('数字时刊','Type clock')],
    calendar:[t('撕页日签','Tear-off'),t('周间光带','Week bands'),t('方格手帐','Journal')],
    weather:[t('温度阶梯','Hourly bars'),t('六格预报','Six hours'),t('湿度仪表','Humidity')],
    todayTodo:[t('进度圆环','Progress dial'),t('时间线','Timeline')],
    almanac:[t('横幅签文','Scrolls'),t('双印对照','Twin seals')],
    performance:[t('分段仪表','Level meters'),t('负载塔','Load towers')],
    music:[t('黑胶唱机','Vinyl'),t('右侧唱片架','Album sleeve')],
    spectrum:[t('镜面声波','Mirror wave'),t('峰值星点','Peaks')],
    pomodoro:[t('专注环','Focus ring'),t('节拍尺','Time ruler')],
    moments:[t('拍立得','Instant print'),t('三联画','Triptych')],
    countdown:[t('纪念票根','Ticket'),t('翻牌计日','Day tiles')],
    organizer:[t('图标展架','Icon shelf'),t('双栏目录','Two columns')],
  }[key];
  const hint=key==='calendar'?t('月历视图生效，日程和待办看板保持原样','For the month grid. Agenda and task board keep their layout.'):
    key==='organizer'?t('窄窗口下双栏自动合并','Two columns merge in narrow windows'):
    key==='clock'?t('更改时间样式会切回原布局','Clock style switches to the original layout'):
    t('仅更改当前组件','Applies to this widget');
  return `<div class="face-picker">
    <header><h2>${t('组件布局','Layout')}</h2><span class="scene-description">${hint}</span>
    </header>
    <div class="face-choices">${[t('原布局','Original'),...labels].map((name,i)=>`<button type="button" data-widget-layout="${i}" aria-pressed="${i===0}">
      <svg aria-hidden="true" viewBox="0 0 180 92" focusable="false">${illustration(key,i)}</svg>
      <span>${name}</span><span class="scene-check" aria-hidden="true"></span></button>`).join('')}</div>
  </div>`;
}

export function vinylSample(){
  const grooves=Array.from({length:10},(_,i)=>`<circle cx="47" cy="46" r="${15+i*1.9}" fill="none" stroke="#bbb9cb" stroke-opacity="${i%3?.22:.4}" stroke-width=".75"/>`).join('');
  return `<circle cx="47" cy="46" r="35" fill="#12111a" stroke="#666475"/>${grooves}
    <path d="M47 46 23 22Q31 14 41 13ZM47 46 71 70Q62 78 53 79Z" fill="#fff" opacity=".15"/>
    <circle cx="47" cy="46" r="13" fill="#eca978"/><circle cx="47" cy="46" r="8" fill="#a44638"/>
    <g fill="#ffe4b9"><circle cx="47" cy="46" r="2"/><circle cx="84" cy="16" r="4"/>
    <path d="M84 16 74 49 67 53" fill="none" stroke="#ffe4b9" stroke-width="2.6" stroke-linecap="round"/>
    <rect x="64" y="50" width="8" height="5" rx="1" transform="rotate(-27 68 53)"/></g>
    <g fill="currentColor"><rect x="98" y="24" width="64" height="5" rx="2.5"/><rect x="98" y="36" width="40" height="4" rx="2" opacity=".56"/>
    <path d="M110 55v10l-9-5zm14 0h3v10h-3zm6 0h3v10h-3zm17 0v10l9-5z"/></g>`;
}
function illustration(key,face=0){
  const txt=(x,y,sz,content,weight=500,ink='currentColor')=>`<text x="${x}" y="${y}" fill="${ink}" font-size="${sz}" font-weight="${weight}" text-anchor="middle">${content}</text>`;
  const dot=(x,y,r,ink='currentColor',alpha=1)=>`<circle cx="${x}" cy="${y}" r="${r}" fill="${ink}" opacity="${alpha}"/>`;
  const box=(x,y,w,h,r=3,opacity=.17,fill='currentColor')=>`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" opacity="${opacity}" fill="${fill}"/>`;
  const line=(path,width=2,ink='currentColor')=>`<path d="${path}" stroke="${ink}" stroke-width="${width}" fill="none" stroke-linejoin="round" stroke-linecap="round"/>`;
  const accent='var(--sample-ink)';
  const ring=(x,y,r,width,opacity,dash='')=>`<circle cx="${x}" cy="${y}" r="${r}" opacity="${opacity}" fill="none" stroke="${accent}" stroke-width="${width}" stroke-dasharray="${dash||'none'}" transform="rotate(-90 ${x} ${y})"/>`;
  const series=(n,draw)=>Array.from({length:n},(_,i)=>draw(i)).join('');
  if(face){
    const strokes=(x,y,widths)=>widths.map((w,i)=>box(x,y+i*11,w,4,2,i?.52:.98)).join('');
    const wave=i=>4+Math.sin(i*.37)**2*14+Math.cos(i*.72)**4*15;
    switch(key){
      case 'clock':
        if(face===1)return series(2,i=>box(25+i*69,15,60,50,6,.68,'#101625')+txt(55+i*69,53,36,i?'08':'10',680)+line(`M${25+i*69} 40h60`,1.6,'#111626'))+
          dot(89.5,36,1.7,accent)+dot(89.5,44,1.7,accent)+txt(90,78,10,'12 / 29   TUE');
        if(face===2)return ring(49,46,29,1.4,.74)+series(12,i=>`<g transform="rotate(${30*i} 49 46)">${line('M49 20v3',1.5)}</g>`)+line('M38 35 49 46 67 36',3)+line('M49 46l-7 17',1.6,accent)+dot(49,46,2.7,accent)+txt(120,52,25,'10:08',600)+txt(120,67,10,'12 / 29',500,accent);
        return txt(64,42,37,'10',750)+txt(64,74,37,'08',350,accent)+line('M94 17v59',1)+txt(121,32,13,'TUE',650)+txt(121,49,10,'12 / 29')+series(10,i=>box(104+i*3.6,58,1.8,i%3?6:10,.9,.92,accent));
      case 'weather':
        if(face===3)return ring(54,46,26,4,.22)+ring(54,46,26,4,1,'99 164')+txt(54,51,16,'68%',650)+dot(105,38,10,accent)+txt(134,45,23,'24°')+txt(121,64,10,'18°  /  26°');
        if(face===2)return dot(43,31,15,accent)+txt(44,69,25,'24°')+series(6,i=>{const x=76+i%3*29,y=15+Math.floor(i/3)*32;return box(x,y,26,29,5)+dot(x+13,y+8,4,i%3?accent:'currentColor')+txt(x+13,y+23,10,(23+i)+'°');});
        return dot(37,23,9,accent)+txt(67,31,22,'24°')+strokes(102,18,[50,32])+series(6,i=>{const h=[14,19,27,25,18,11][i];return box(29+i*23,72-h,8,h,4,.96,i? 'currentColor':accent)+dot(33+i*23,79,1.5);});
      case 'calendar':{
        if(face===2)return series(5,i=>box(39+i*23,9,20,74,7,i===2?.53:.13,i===2?accent:'currentColor'))+
          series(42,i=>dot(26+i%6*23,16+Math.floor(i/6)*10,i===21?4:1.55,i===21?accent:'currentColor'));
        const w=face===1?13:18,x=face===1?77:36;
        return (face===1?box(21,17,44,58,6)+box(21,17,44,13,4,.95,accent)+txt(43,61,25,'29',650):line('M28 14h124',1.4,accent))+
          series(35,i=>{const a=x+i%7*w,b=23+Math.floor(i/7)*13;return (face===3?box(a-8,b-5.5,16,11,2,.2):'')+dot(a,b,i===17?5:1.65,i===17?accent:'currentColor',i===17?1:.8);});
      }
      case 'todayTodo':return face===1?ring(46,46,22,5,.16)+ring(46,46,22,5,1,'93 139')+txt(46,50,12,'67%')+strokes(82,32,[65,45,61]):
        line('M37 26v42',1.4,accent)+series(3,i=>dot(37,25+i*21,5,accent)+box(53,23+i*21,89-i*14,4,2,.9-i*.15)+box(51,35+i*21,98,1));
      case 'almanac':return txt(90,26,14,'冬月廿一',600)+series(2,i=>{const x=face===1?25:26+i*67,y=face===1?32+i*23:33;
        return box(x,y,face===1?130:61,face===1?20:43,5)+txt(x+(face===1?13:30),y+15,13,i?'忌':'宜',650,accent)+box(x+(face===1?28:10),y+(face===1?8:26),face===1?85:41,4,2,.7);});
      case 'performance':return series(3,i=>{const val=[.72,.34,.54][i],x=46+i*44;
        return face===1?txt(35,28+i*21,9,['CPU','GPU','RAM'][i])+series(17,j=>box(56+j*6,20+i*21,4,10,1,j<17*val?.96:.18,j<17*val?accent:'currentColor')):
          box(x-12,22,24,43,5)+box(x-12,65-val*43,24,val*43,4,.95,accent)+txt(x,79,9,['CPU','GPU','RAM'][i]);});
      case 'music':if(face===2)return strokes(23,23,[65,45])+line('M23 68h65',2,accent)+dot(44,68,3,accent)+box(102,22,51,53,6)+box(107,17,51,53,6,.92,accent)+txt(132,52,23,'♫',500,'#283049');return vinylSample();
      case 'spectrum':return face===1?[1,-1].map(sign=>line('M'+Array.from({length:40},(_,i)=>`${12+i*4} ${46+sign*wave(i)}`).join(' L'),2,sign===1?'currentColor':accent)).join(''):
        series(28,i=>line(`M${22+i*5} 72v-${wave(i)*1.65}`,1)+dot(22+i*5,72-wave(i)*1.65,2.2,accent));
      case 'pomodoro':return (face===1?ring(46,46,25,5,.2)+ring(46,46,25,5,1,'92 158')+txt(46,50,11,'2 / 4')+txt(119,54,26,'18:40',590):
        txt(90,48,33,'18:40',590)+series(24,i=>box(31+5*i,i%6?61:56,3,i%6?10:15,1,i<17?1:.3,accent)));
      case 'moments':return series(face===1?1:3,i=>{const x=face===1?54:24+i*45,y=face===1?12:i===1?12:18;
        return box(x,y,face===1?72:41,68,3,.98)+box(x+3,y+3,face===1?66:35,face===1?52:62,2,1,'#345264')+dot(x+20,y+19,8,accent);});
      case 'countdown':if(face===1)return box(21,15,138,62,8,.12)+txt(52,55,29,'07',660,accent)+series(10,i=>dot(80,22+i*5.4,1))+strokes(92,29,[53,36])+series(18,i=>box(92+i*3,53,i%3?1:2,10,0,.7));break;
      case 'organizer':if(face===2)return series(6,i=>{const x=21+i%2*71,y=16+Math.floor(i/2)*21;return box(x,y,66,18,5)+box(x+4,y+4,10,10,3,.9,accent)+box(x+19,y+7,35,4,2,.82);});break;
    }
  }
  switch(key){
    case 'clock':return txt(90,56,45,'10:08',350)+txt(90,73,9,'T U E   /   1 2 . 2 9',600,accent);
    case 'calendar':return txt(49,54,32,'29',560)+txt(49,69,10,'DEC',650,accent)+
      series(28,i=>dot(86+(i%7)*10,30+Math.floor(i/7)*11,i===15?4.5:1.8,i===15?accent:'currentColor',i===15?1:.65));
    case 'weather':return dot(62,41,15,accent)+series(8,i=>`<g transform="rotate(${45*i} 62 41)">${line('M62 18v3',2.1,accent)}</g>`)+
      dot(49,54,10)+dot(62,49,14)+dot(75,55,9)+box(48,54,26,10,0,1)+txt(119,58,34,'24°',400);
    case 'todayTodo':return series(3,i=>box(36,22+i*19,12,12,4,i===0?1:.24,i===0?accent:'currentColor')+
      box(57,26+i*19,[75,90,53][i],4,2,.8-i*.2))+line('M39 28l2 2 4-5',1.8,'#244047');
    case 'almanac':return box(53,15,74,64,7,.14)+box(57,19,66,56,5,.11)+txt(89,57,28,t('吉','吉'),400,accent)+line('M62 25v42M118 25v42',.7,accent);
    case 'performance':return series(3,i=>ring(42+i*48,46,17,4,.23)+ring(42+i*48,46,17,4,1,['71 108','41 108','87 108'][i])+txt(42+i*48,50,10,['CPU','GPU','RAM'][i],600));
    case 'music':return box(22,18,52,52,8,.8,accent)+txt(48,53,23,'♫',500,'#283049')+box(88,26,68,5,2,.94)+box(88,39,44,4,2,.6)+line('M88 61h66',2)+dot(112,61,3,accent);
    case 'spectrum':return series(29,i=>{const h=5+Math.pow(Math.sin(i*.39),2)*22+Math.pow(Math.cos(i*.66),4)*19;
      return box(18+5*i,46-h/2,3,h,1.5,.99,i%8<4?accent:'currentColor');});
    case 'pomodoro':return ring(90,46,31,4,.25)+ring(90,46,31,4,1,'146 195')+txt(90,51,16,'25:00',600);
    case 'moments':return `<g transform="rotate(-12 81 45)">${box(45,18,72,54,4,.72)}</g><g transform="rotate(8 99 49)">${box(62,20,72,55,4,1)}${box(66,24,64,43,2,1,'#24495c')}${dot(111,37,7,accent)}<path d="M66 60 83 38 102 59 113 48 130 63V67H66Z" fill="#66bdbb"/></g>`;
    case 'countdown':return box(45,20,42,53,6,.16)+box(93,20,42,53,6,.16)+txt(66,58,33,'0',550)+txt(114,58,33,'7',550)+line('M45 46h90',1,'#172433');
    case 'organizer':return series(6,i=>{const x=43+(i%3)*35,y=21+Math.floor(i/3)*30;
      return box(x,y,24,23,6,.25)+box(x+4,y+6,8,4,1.4,.94,accent)+box(x+4,y+8,16,10,2,.94,i%2?'currentColor':accent);});
    default:return '';
  }
}
export function widgetSample(key){
  const graphic=illustration(key);
  return graphic?`<span aria-hidden="true" class="scene-sample"><svg viewBox="0 0 180 92" focusable="false">${graphic}</svg></span>`:'';
}

const desktopLabels=()=>({
  original:[t('双岸留白','Twin shores'),t('初始布局','Original layout')],
  desk:[t('专注工位','Workspace'),t('左侧大收纳','Wide organizer')],
  journal:[t('晨间手帐','Day planner'),t('日历与待办','Calendar & tasks')],
  stage:[t('声波舞台','Sound stage'),t('音乐居中','Music in focus')],
  gallery:[t('壁纸画廊','Gallery'),t('中央大留白','Open center')],
});
export function desktopPicker(){
  return `<section class="scene-chooser desk-plans" data-desk-plans aria-label="${t('桌面布局','Desktop layouts')}">
    <header><h2>${t('桌面布局','Desktop layouts')}</h2>
      <span class="scene-description">${t('调整主屏组件的位置和大小，保留款式与内容','Arrange primary widgets without changing styles or content')}</span>
      <div class="desk-actions">
        <button type="button" data-cat-toggle aria-pressed="false" aria-label="${t('跟随小猫','Cursor cat')}">＋ ${t('跟随小猫','Cursor cat')}</button>
        <button type="button" data-garden-toggle aria-pressed="false">♧ Token 花园</button>
        <button type="button" data-plan-undo disabled>↶ ${t('撤回切换','Undo switch')}</button>
        <button type="button" data-plan-new>＋ ${t('保存当前布局','Save current')}</button>
      </div>
    </header>
    <div class="desk-editor" hidden>
      <input type="text" data-plan-name maxlength="18" autocomplete="off" aria-label="${t('布局名称','Layout name')}" placeholder="${t('输入方案名称','Name your layout')}">
      <button type="button" data-plan-save>${t('保存','Save')}</button>
      <button type="button" data-plan-cancel>${t('取消','Cancel')}</button>
    </div>
    <div class="desk-shelf" data-plan-list></div>
    <div class="desk-result" role="status" aria-live="polite"></div>
  </section>`;
}
function planCard(plan,active){
  const custom=plan.id.startsWith('user');
  const [name,hint]=custom?[plan.name,t('我的布局','My layout')]:desktopLabels()[plan.id];
  const outer=document.createElement('div');
  outer.className='desk-item';
  outer.dataset.style=custom?'own':plan.id;
  const button=document.createElement('button');
  button.type='button';
  button.dataset.planApply=plan.id;
  button.setAttribute('aria-pressed',String(active));
  button.title=name+' · '+hint;
  // The native side supplies the same geometry used by the placement engine.
  const blocks=plan.rects.map(([x,y,w,h,key])=>`<rect x="${x+7}" y="${y+7}" width="${Math.max(1,w-14)}" height="${Math.max(1,h-14)}" rx="40" data-block="${key}"/>`).join('');
  button.innerHTML=`<svg viewBox="0 0 2560 1440" aria-hidden="true"><rect class="desk-island" x="1115" y="25" width="330" height="48" rx="24"/>
    <g>${blocks}</g><rect class="desk-dock" x="930" y="1304" width="700" height="86" rx="43"/></svg>
    <span class="desk-title"></span><span class="desk-hint"></span>`;
  button.querySelector('.desk-title').textContent=name;
  button.querySelector('.desk-hint').textContent=hint;
  outer.append(button);
  if(custom){
    const remove=document.createElement('button');
    remove.type='button';
    remove.dataset.planRemove=plan.id;
    remove.title=t('删除方案','Delete layout')+' · '+name;
    remove.setAttribute('aria-label',remove.title);
    remove.textContent='×';
    outer.append(remove);
  }
  return outer;
}
export function mountDesktopPicker(root,send){
  let panel=null,pending=false,confirmId='',last=null;
  const find=selector=>panel.querySelector(selector);
  const status=(text,error=false)=>{
    const line=find('.desk-result');
    line.textContent=text;
    line.classList.toggle('is-error',error);
  };
  function submit(fields){
    if(pending)return;
    confirmId='';
    pending=true;
    panel.setAttribute('aria-busy','true');
    if(!send(fields)){
      pending=false;
      panel.removeAttribute('aria-busy');
      status(t('请检查布局名称','Check the layout name'),true);
    }
  }
  function edit(show){
    find('.desk-editor').hidden=!show;
    if(show){find('[data-plan-name]').focus();find('[data-plan-name]').select();}
    else find('[data-plan-new]').focus();
    status('');
  }
  function save(){
    const name=find('[data-plan-name]').value.trim();
    if(!name)return status(t('请输入布局名称','Enter a layout name'),true);
    if(Object.values(desktopLabels()).some(([title])=>name===title))
      return status(t('这个名称已使用，请换一个','This name is already in use'),true);
    submit({op:'save',name});
  }
  function receive(m){
    if(!panel||!panel.isConnected)return;
    pending=false;
    panel.removeAttribute('aria-busy');
    last=m;
    const list=find('[data-plan-list]');
    const focused=list.contains(document.activeElement);
    list.replaceChildren(...m.items.map(p=>planCard(p,p.id===m.active)));
    if(focused)list.querySelector('[aria-pressed="true"]')?.focus({preventScroll:true});
    find('[data-plan-undo]').disabled=!m.canUndo;
    find('[data-plan-new]').disabled=m.items.length>=15||!m.items.length;
    if(m.result==='saved'){
      edit(false);
      find('[data-plan-name]').value='';
      list.querySelector('[aria-pressed="true"]')?.scrollIntoView({block:'nearest'});
    }
    const errors={
      empty:t('主屏暂时没有可排列的组件','No primary widgets on this display'),
      fit:t('当前屏幕无法容纳这套布局','This layout does not fit this display'),
      invalid:t('请检查名称后重试','Check the layout name'),
      storage:t('无法读写布局文件，已保留当前布局','Could not access layout storage. Your arrangement was kept.'),
      duplicate:t('这个名称已使用，请换一个','This name is already in use'),
      full:t('已保存 10 套自定义布局','You have saved 10 custom layouts'),
      blocked:t('未能切换，已恢复原布局。请检查组件是否锁定或尺寸受限','Restored previous positions. Check widget locks and size limits.'),
      rollback:t('部分组件未能恢复，请检查当前位置','Some widgets could not be restored. Check their positions.'),
    };
    const notes={ready:m.active?'':t('桌面位置已调整，可以保存为新布局','Positions changed. Save as a new layout to keep them.'),
      saved:t('已保存当前布局','Layout saved'),removed:t('已删除方案，桌面保持不变','Layout removed. Your desktop is unchanged.'),
      undone:t('已回到上一次的位置','Previous positions restored'),applied:t('已切换布局','Layout applied')};
    status(errors[m.result]||notes[m.result]||'',!!errors[m.result]);
  }
  function sync(){
    const next=root.querySelector('[data-desk-plans]');
    if(panel===next)return;
    panel=next;
    if(!panel)return;
    pending=false;confirmId='';
    panel.addEventListener('click',event=>{
      const b=event.target.closest('button');
      if(!b||pending)return;
      const d=b.dataset;
      if(d.planRemove){
        if(confirmId===d.planRemove)return submit({op:'remove',id:d.planRemove});
        confirmId=d.planRemove;
        const name=last.items.find(p=>p.id===confirmId)?.name||'';
        return status(t('再次点击 × 删除方案「','Click × again to remove “')+name+t('」，桌面保持不变','”. Your desktop will stay as it is.'));
      }
      confirmId='';
      if(d.planApply)return submit({op:'apply',id:d.planApply});
      if('planUndo' in d)return submit({op:'undo'});
      if('planNew' in d)return edit(true);
      if('planCancel' in d)return edit(false);
      if('planSave' in d)save();
    });
    panel.addEventListener('keydown',e=>{
      if(e.isComposing||!e.target.matches('[data-plan-name]'))return;
      if(e.key==='Enter'){e.preventDefault();save();}
      if(e.key==='Escape'){e.preventDefault();edit(false);}
    });
    submit({op:'snapshot'});
  }
  // A native drag may have changed the positions while the manager was in the background.
  root.ownerDocument?.defaultView?.addEventListener('focus',()=>{
    if(!panel?.isConnected||pending||!last)return;
    const previous=last;
    // Allow the click that brought the manager forward to complete first.
    setTimeout(()=>{
      if(panel?.isConnected&&last===previous&&!pending&&find('.desk-editor').hidden&&!confirmId)submit({op:'snapshot'});
    },350);
  });
  return {sync,receive};
}
