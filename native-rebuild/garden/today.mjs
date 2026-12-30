// Local, one-shot adapter for Token Garden. No network, history cache or conversation output.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {DatabaseSync} from 'node:sqlite';
import {zstdDecompressSync} from 'node:zlib';
import {fileURLToPath} from 'node:url';
import {codexExtract,createCodexTracker,walkJsonl,claudeRow,openCodeTotal} from './upstream.mjs';

const join=path.join;
const number=n=>Number.isSafeInteger(n)&&n>=0?n:0;
function parse(text){try{return JSON.parse(text)}catch{return null}}
function stamp(t){return typeof t==='number'?(t<1e11?t*1000:t):Date.parse(t)}
const dayKey=d=>d.getFullYear()*10000+(d.getMonth()+1)*100+d.getDate();
const jsonl=name=>name.endsWith('.jsonl');
function query(file,fn){
  const db=new DatabaseSync(file,{readOnly:true,allowExtension:false});
  try{db.exec('PRAGMA query_only=ON;PRAGMA busy_timeout=300');return fn(db)}
  finally{db.close()}
}
// Read from the end so an old but active rollout does not require a full rescan.
// Bound memory even for a tool response with a very long single line.
function codexToday(file,start,end){
  const rows=[],fd=fs.openSync(file,'r');
  const chunk=Buffer.alloc(256*1024);
  let tail=Buffer.alloc(0),discard=false;
  try{
    let pos=fs.fstatSync(fd).size;
    scan:while(pos>0){
      const count=Math.min(pos,chunk.length);pos-=count;
      const n=fs.readSync(fd,chunk,0,count,pos);
      const view=Buffer.concat([chunk.subarray(0,n),tail]);
      let last=view.length;
      while(last>0){
        const eol=view.lastIndexOf(10,last-1);
        if(eol<0&&pos>0)break;
        const line=view.subarray(eol+1,last);last=eol;
        if(discard){discard=false;continue}
        if(!line.length||line.length>131072)continue;
        const head=line.subarray(0,230).toString();
        if(!/^\{"timestamp":/.test(head))continue;
        const ts=Date.parse(head.slice(14,head.indexOf('"',14)));
        if(ts<start-86400000)break scan;
        if(!/token_(count|usage_record)/.test(head))continue;
        const msg=parse(line);
        if(!msg||msg.type!=='event_msg'&&!['token_count_record','token_usage_record'].includes(msg.type))continue;
        const event=codexExtract(msg);
        if(!event)continue;
        rows.push([stamp(msg.timestamp),event]);
        if(stamp(msg.timestamp)<start)break scan;
      }
      if(last>131072){discard=true;tail=Buffer.alloc(0)}
      else tail=last>0?Buffer.from(view.subarray(0,last)):Buffer.alloc(0);
    }
  }finally{fs.closeSync(fd)}
  const tracker=createCodexTracker();
  let count=0;
  for(const [ts,event] of rows.reverse()){
    const selected=tracker.select(event);
    if(ts>=start&&ts<end&&selected)count+=number(selected.total);
  }
  return count;
}
function readDeepSeek(file,record){
  // DeepSeek Harness appends independent zstd frames. Only assistant/message
  // is authoritative. The stream nested in each message repeats its usage.
  const b=fs.readFileSync(file),magic=Buffer.from('28b52ffd','hex');
  if(b.indexOf(magic)!==0)throw Error('Unsupported recording');
  let offset=0,session=path.basename(file);
  while(offset<b.length){
    const next=b.indexOf(magic,offset+4);
    const bytes=zstdDecompressSync(b.subarray(offset,next<0?b.length:next),{maxOutputLength:32*1024*1024});
    for(const line of bytes.toString().split('\n')){
      const row=parse(line);
      if(!row)continue;
      if(row.id&&row.version)session=row.id;
      if(row.type==='assistant/message')record(session+':'+row.seq,row.time,row.data?.usage?.totalTokens);
    }
    if(next<0)break;
    offset=next;
  }
}
export function collect(home=os.homedir(),env=process.env,now=new Date()){
  const start=new Date(now).setHours(0,0,0,0),end=new Date(now).setHours(24,0,0,0);
  const recent=file=>fs.statSync(file).mtimeMs>=start;
  const result={date:dayKey(now),version:1};
  function source(name,fn){
    const records=new Map();
    const add=(key,time,value)=>{
      const t=stamp(time);
      if(t>=start&&t<end&&number(value))records.set(key,Math.max(records.get(key)||0,value));
    };
    try{
      const present=fn(add);
      result[name]=present?[...records.values()].reduce((a,b)=>a+b,0):-1;
    }catch{result[name]=-2}
  }
  source('codex',add=>{
    const roots=new Set([env.CODEX_HOME||join(home,'.codex')]);
    const seen=new Set();
    for(const base of roots){
      const files=walkJsonl(join(base,'sessions'),s=>s.startsWith('rollout-')&&jsonl(s));
      for(const f of files){
        if(!recent(f)||seen.has(path.basename(f)))continue;
        seen.add(path.basename(f));
        add(f,start,codexToday(f,start,end));
      }
      if(files.length)return true;
    }
    return false;
  });
  for(const name of ['claude','workBuddy']){
    source(name,add=>{
      const bases=name==='claude'?[env.CLAUDE_CONFIG_DIR||join(home,'.claude')]:
        [join(home,'.workbuddy'),join(home,'.workbuddy-ai')];
      const files=bases.flatMap(p=>walkJsonl(join(p,'projects'),jsonl));
      for(const file of files.filter(recent)){
        for(const l of fs.readFileSync(file,'utf8').split('\n')){
          if(!l.includes('"usage"'))continue;
          const o=parse(l);
          if(!o?.message?.usage)continue;
          if(name==='claude'){
            const a=claudeRow(o);
            if(a)add(a.key,o.timestamp,a.total);
          }else{
            const u=o.message.usage;
            const key=o.providerData?.messageId||o.id;
            if(key)add(key,o.timestamp,u.total_tokens??(number(u.input_tokens)+number(u.output_tokens)));
          }
        }
      }
      return files.length;
    });
  }
  source('openCode',add=>{
    const file=join(env.XDG_DATA_HOME||join(home,'.local','share'),'opencode','opencode.db');
    if(!fs.existsSync(file))return false;
    return query(file,db=>{
      let found=false;
      for(const table of ['session_message','message']){
        if(!db.prepare("SELECT 1 FROM sqlite_master WHERE type='table' AND name=?").get(table))continue;
        found=true;
        const where=table==='session_message'?" AND type='assistant'":'';
        const stmt=db.prepare('SELECT id,time_created,data FROM '+table+' WHERE time_created>=? AND time_created<?'+where);
        for(const row of stmt.iterate(start,end))add(row.id,row.time_created,openCodeTotal(parse(row.data)));
      }
      return found;
    });
  });
  source('hermes',add=>{
    const root=env.HERMES_HOME||join(home,'.hermes'),profiles=join(root,'profiles');
    const files=[join(root,'state.db')];
    if(fs.existsSync(profiles))for(const d of fs.readdirSync(profiles,{withFileTypes:true}))
      if(d.isDirectory())files.push(join(profiles,d.name,'state.db'));
    const available=files.filter(f=>fs.existsSync(f));
    for(const file of available)query(file,db=>{
      const cols=new Set(db.prepare('pragma table_info(sessions)').all().map(x=>x.name));
      if(!cols.has('input_tokens'))return;
      const sum=['input_tokens','output_tokens','cache_read_tokens','cache_write_tokens'].filter(k=>cols.has(k)).map(k=>'coalesce('+k+',0)').join('+');
      const stmt=db.prepare('SELECT id,started_at,'+sum+' AS n FROM sessions WHERE started_at>=? AND started_at<?');
      for(const row of stmt.iterate(start/1000,end/1000))add(row.id,row.started_at,row.n);
    });
    return available.length;
  });
  source('deepSeek',add=>{
    const files=walkJsonl(join(home,'.dsh','sessions'),name=>name.endsWith('.jsonl.zstd'));
    for(const file of files.filter(recent))readDeepSeek(file,add);
    return files.length;
  });
  source('gemini',add=>{
    const files=walkJsonl(join(home,'.gemini','tmp'),(name,p)=>path.basename(path.dirname(p))==='chats'&&/^session-.*\.json(l)?$/.test(name));
    for(const file of files.filter(recent)){
      const text=fs.readFileSync(file,'utf8');
      const events=jsonl(file)?text.split('\n').map(parse):parse(text)?.messages;
      if(!Array.isArray(events))throw Error('Unsupported chat format');
      for(const msg of events)if(msg?.type==='gemini'&&msg.tokens)add(msg.id||msg.timestamp,msg.timestamp,msg.tokens.total);
    }
    return files.length;
  });
  return result;
}
if(process.argv[1]&&path.resolve(process.argv[1])===fileURLToPath(import.meta.url)){
  const output=JSON.stringify(collect())+'\n';
  if(!process.argv[2])process.stdout.write(output);
  else{
    const target=path.resolve(process.argv[2]);
    fs.writeFileSync(target+'.tmp',output,{encoding:'utf8',mode:0o600});
    fs.renameSync(target+'.tmp',target);
  }
}
