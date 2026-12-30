// Per-component surface settings. The glass controls follow LumeStudioSettings
// in material_api.h; Acrylic defaults follow acrylic_background.h.

// The components with their own set (glass_scope.h); a page exists for some.
export const glassComponents=['dock','dynamicIsland','calendar','notes','organizer','radial','music','weather','almanac','performance','todayTodo','clock','pomodoro','countdown','moments'];

// key: [min, max, step, default]
export const glassRanges={
  refThickness:[1,80,0.01,20],refFactor:[1,4,0.01,1.4],refDistance:[0,0.2,0.001,0.05],refDispersion:[0,50,0.01,7],
  tintRed:[0,255,1,255],tintGreen:[0,255,1,255],tintBlue:[0,255,1,255],tintAlpha:[0,1,0.01,0],
  blurRadius:[1,200,1,1],
  glareAngle:[-180,180,0.01,0],glareFactor:[0,120,0.01,90],glareRange:[0,100,0.01,30],glareHardness:[0,100,0.01,20],
  glareConvergence:[0,100,0.01,50],glareOppositeFactor:[0,100,0.01,80],
  fresnelFactor:[0,100,0.01,20],fresnelRange:[0,100,0.01,30],fresnelHardness:[0,100,0.01,20],
  darkEdgeFactor:[0,100,1,30],darkEdgeWidth:[0,10,0.1,1],darkEdgeRange:[0,100,1,75],darkEdgeFade:[0,100,1,67],
  darkEdgeSoftness:[0,5,0.1,0],darkEdgeLighting:[0,100,1,25],
  shadowFactor:[0,100,0.01,15],shadowExpand:[2,100,0.01,25],shadowX:[-20,20,0.1,0],shadowY:[-20,20,0.1,-10],
  // 磨砂玻璃 reads only these three.
  frostTint:[0,100,1,70],frostBlur:[0,100,1,60],frostBrightness:[0,100,1,50],
  acrylicOpacity:[0,100,1,66],acrylicBlur:[0,100,1,60],acrylicGrain:[0,100,1,12],
  // The widget's corner radius (DIP); no glass value, it shapes any material.
  cornerRadius:[0,48,1,22],
};
// The desktop widgets whose corner radius can be set.
export const cornerComponents=['dock','calendar','weather','almanac','performance','todayTodo','clock','pomodoro','countdown','moments'];
export const acrylicKeys=['acrylicColor','acrylicOpacity','acrylicBlur','acrylicGrain'];
export const glassDefaults=()=>({...Object.fromEntries(Object.entries(glassRanges).map(([key,range])=>[key,range[3]])),blurEdge:true,acrylicColor:0x203942});

const exact=(value,keys)=>!!value&&typeof value==='object'&&!Array.isArray(value)&&Object.keys(value).length===keys.length&&keys.every(key=>Object.hasOwn(value,key));
export const validGlassValue=(key,value)=>key==='blurEdge'?typeof value==='boolean':
  key==='acrylicColor'?Number.isInteger(value)&&value>=0&&value<=0xffffff:
  Object.hasOwn(glassRanges,key)&&typeof value==='number'&&Number.isFinite(value)&&value>=glassRanges[key][0]&&value<=glassRanges[key][1]&&
    (!acrylicKeys.includes(key)||Number.isInteger(value));
// A value put on its control's step and inside its range.
export function glassValue(key,value) {
  const [min,max,step]=glassRanges[key],decimals=step>=1?0:step>=0.1?1:step>=0.01?2:3;
  return Number(Math.min(max,Math.max(min,value)).toFixed(decimals));
}
export const glassDecimals=key=>{const step=glassRanges[key][2];return step>=1?0:step>=0.1?1:step>=0.01?2:3;};
export const sceneKeys=['clock','calendar','weather','todayTodo','almanac','performance','music','spectrum','pomodoro','moments','countdown','organizer'];
export const layoutLimit=key=>['clock','calendar','weather'].includes(key)?3:2;
const validLayout=(key,v)=>sceneKeys.includes(key)&&Number.isInteger(v)&&v>=0&&v<=layoutLimit(key);
const sceneValue=(key,value)=>Number.isInteger(value)&&value>=(key==='all'?0:-1)&&value<=3;
const planId=id=>typeof id==='string'&&/^(original|desk|journal|stage|gallery|user[0-9])$/.test(id);
const planName=name=>typeof name==='string'&&name.trim().length>0&&[...name].length<=18&&!/[\u0000-\u001f]/.test(name);
export function validDesktopLayoutsState(m){
  return exact(m,['version','type','active','items','canUndo','result'])&&m.version===1&&m.type==='desktop-layouts-state'&&
    (m.active===''||planId(m.active))&&typeof m.canUndo==='boolean'&&
    ['ready','applied','undone','saved','removed','blocked','empty','fit','invalid','full','storage','rollback','duplicate'].includes(m.result)&&
    Array.isArray(m.items)&&m.items.length<=15&&m.items.every(p=>exact(p,['id','name','rects'])&&planId(p.id)&&
      (p.id.startsWith('user')?planName(p.name):p.name==='')&&Array.isArray(p.rects)&&p.rects.length<=13&&p.rects.every(r=>
        Array.isArray(r)&&r.length===5&&r.slice(0,4).every(n=>Number.isInteger(n)&&Math.abs(n)<=65536)&&(sceneKeys.includes(r[4])||r[4]==='garden')));
}
export function validGlassSettingsCommand(action,fields={}) {
  if(action==='garden')return exact(fields,['value'])&&typeof fields.value==='boolean';
  if(action==='desktopLayouts'){
    if(['snapshot','undo'].includes(fields?.op))return exact(fields,['op']);
    if(fields?.op==='save')return exact(fields,['op','name'])&&planName(fields.name);
    return ['apply','remove'].includes(fields?.op)&&exact(fields,['op','id'])&&planId(fields.id)&&
      (fields.op!=='remove'||fields.id.startsWith('user'));
  }
  if(action==='layout')return exact(fields,['component','value'])&&validLayout(fields.component,fields.value);
  if(action==='scene')return exact(fields,['component','value'])&&(fields.component==='all'||sceneKeys.includes(fields.component))&&sceneValue(fields.component,fields.value);
  if(action==='snapshot')return exact(fields,[]);
  if(action==='reset')return glassComponents.includes(fields?.component)&&(exact(fields,['component'])||
    (exact(fields,['component','target'])&&['glass','acrylic'].includes(fields.target)));
  return action==='set'&&exact(fields,['component','key','value','final'])&&glassComponents.includes(fields.component)&&
    validGlassValue(fields.key,fields.value)&&typeof fields.final==='boolean';
}
export function validGlassSettingsState(message) {
  const keys=Object.keys(glassDefaults());
  const fields=['version','type','components','saved'];
  if(message&&Object.hasOwn(message,'layouts')){
    if(!exact(message.layouts,sceneKeys)||!sceneKeys.every(k=>validLayout(k,message.layouts[k])))return false;
    fields.push('layouts');
  }
  if(message&&Object.hasOwn(message,'scenes')){
    const names=['all',...sceneKeys];
    if(!exact(message.scenes,names)||!names.every(k=>sceneValue(k,message.scenes[k])))return false;
    fields.push('scenes');
  }
  return exact(message,fields)&&message.version===1&&message.type==='glass-settings-state'&&
    typeof message.saved==='boolean'&&exact(message.components,glassComponents)&&
    glassComponents.every(component=>exact(message.components[component],keys)&&
      keys.every(key=>validGlassValue(key,message.components[component][key])));
}
