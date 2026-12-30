import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import {DatabaseSync} from 'node:sqlite';
import {zstdCompressSync} from 'node:zlib';
import {collect} from '../../garden/today.mjs';

test('local garden counts each source once without copying message content',t=>{
  const home=fs.mkdtempSync(path.join(os.tmpdir(),'garden-fixture-'));
  t.after(()=>fs.rmSync(home,{recursive:true,force:true}));
  const now=new Date(),ts=now.toISOString();
  const write=(name,content)=>{
    const file=path.join(home,name);
    fs.mkdirSync(path.dirname(file),{recursive:true});
    fs.writeFileSync(file,content);
    return file;
  };
  const line=v=>JSON.stringify(v)+'\n';
  const event=(time,total,step)=>line({timestamp:time,type:'event_msg',payload:{type:'token_count',
    info:{total_token_usage:{total_tokens:total},last_token_usage:{total_tokens:step}}}});
  write('.codex/sessions/rollout-day.jsonl',event(new Date(new Date(now).setHours(0,0,0,-1)).toISOString(),100,100)+
    event(ts,100,100)+event(ts,103,3)+event(ts,103,3));
  const claude=line({type:'assistant',timestamp:ts,requestId:'1',message:{id:'2',role:'assistant',content:'private',usage:{input_tokens:2,output_tokens:6,cache_read_input_tokens:3}}});
  write('.claude/projects/sample.jsonl',claude+claude);
  const wb=line({id:'1',timestamp:now.getTime(),message:{usage:{total_tokens:28}}});
  for(const dir of ['.workbuddy','.workbuddy-ai'])write(dir+'/projects/a.jsonl',wb);
  write('.gemini/tmp/a/chats/session-a.json',line({messages:[{id:'1',timestamp:ts,type:'gemini',tokens:{total:7}}]}));
  const frame=zstdCompressSync(line({type:'assistant/message',seq:2,time:now.getTime(),data:{usage:{totalTokens:32},stream:[{usage:{totalTokens:32}}]}}));
  write('.dsh/sessions/a.jsonl.zstd',Buffer.concat([zstdCompressSync(line({id:'a',version:1})),frame,frame]));
  const oc=new DatabaseSync(write('.local/share/opencode/opencode.db',''));
  oc.exec('CREATE TABLE session_message(id,type,time_created,data)');
  oc.prepare('INSERT INTO session_message VALUES(?,?,?,?)').run('k','assistant',now.getTime(),JSON.stringify({tokens:{input:3,output:4,cache:{read:2}}}));
  oc.close();
  const hm=new DatabaseSync(write('.hermes/state.db',''));
  hm.exec('CREATE TABLE sessions(id,started_at,input_tokens,output_tokens,cache_read_tokens)');
  hm.prepare('INSERT INTO sessions VALUES(?,?,?,?,?)').run('k',now.getTime()/1000,4,8,10);
  hm.close();
  const {date,version,...s}=collect(home,{},now);
  assert.deepEqual(s,{codex:3,claude:11,workBuddy:28,gemini:7,deepSeek:32,openCode:9,hermes:22});
  assert.equal(version,1);assert.ok(date>20200101);
});
