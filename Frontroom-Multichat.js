'use strict';
const http=require('http'), lib=require('@crowbartools/firebot-types'), api=lib.default||lib;
const clients=new Set(), recent=[];
let server,off,timer;
function publish(m){
 const data='data: '+JSON.stringify(m)+'\n\n';
 for(const r of clients) if(!r.write(data)) r.destroy();
}
let fallback=new Map(),loading=false,last=0;
async function refresh(){
 if(loading||Date.now()-last<300000)return;
 const chat=api.twitch.api.chat;
 if(!chat.streamerClient)return;
 loading=true;last=Date.now();
 try{
  const list=await chat.streamerClient.chat.getGlobalEmotes();
  const next=new Map();
  for(const e of list)if(e.id&&e.name)next.set(e.name,'https://static-cdn.jtvnw.net/emoticons/v2/'+encodeURIComponent(e.id)+'/static/dark/2.0');
  if(next.size)fallback=next;
 }catch{}finally{loading=false}
}
function parse(m,text){
 const known=new Map();
 for(const p of m.parts||[]){
  if(!/emote/i.test(p.type))continue;
  const url=p.url||p.animatedUrl||(p.id&&'https://static-cdn.jtvnw.net/emoticons/v2/'+encodeURIComponent(p.id)+'/static/dark/2.0');
  if(url)known.set(p.text||p.name,url);
 }
 return text.split(/\s+/).filter(word=>known.has(word)||fallback.has(word)).slice(0,40).map(word=>[word,known.get(word)||fallback.get(word)]);
}
function receive(e){
 if(e.source?.id!=='twitch'||e.event?.id!=='chat-message')return;
 const m=e.meta?.chatMessage||{}, text=m.rawText||e.meta?.messageText;
 if(!text)return;
 const row={name:m.userDisplayName||m.displayName||m.username||e.meta.username,id:m.id,
 color:m.color,text,time:Date.now(),badges:(m.badges||[]).slice(0,6).map(b=>b.title),
 emotes:parse(m,text)};
 recent.push(row);if(recent.length>50)recent.shift();publish(row);
}
function handle(req,res){
 const finish=n=>{res.writeHead(n);res.end()};
 if(req.headers.host!=='127.0.0.1:18765'||req.headers.origin||req.headers['x-frontroom']!=='1')return finish(403);
 if(req.method==='GET'&&req.url==='/events'&&clients.size<5){
  res.writeHead(200,{'Content-Type':'text/event-stream','Cache-Control':'no-store'});
  res.write(': ready\n\n'); for(const m of recent)res.write('data: '+JSON.stringify(m)+'\n\n');
  clients.add(res);res.on('close',()=>clients.delete(res));return;
 }
 if(req.method!=='POST'||req.url!=='/send'||!(+req.headers['content-length']<=4096))return finish(400);
 let data='';req.setEncoding('utf8');req.on('data',chunk=>data+=chunk);
 req.on('end',async()=>{
  try{
   const {text,bot,reply}=JSON.parse(data),chat=api.twitch.api.chat;
   if(typeof bot!=='boolean'||typeof text!=='string'||!text.trim()||text.length>500||/[\r\n]/.test(text)||text.trim().startsWith('/')||(reply&&!/^[\w-]{1,128}$/.test(reply)))return finish(400);
   if(bot&&(!chat.accounts?.bot?.userId||!chat.botClient))return finish(409);
   const result=await chat.sendChatMessage(text,reply||null,bot);
   finish(result?.success?204:502);
  }catch{finish(500)}
 });
}
module.exports={manifest:{name:'Frontroom Multichat',author:'Frontroom Recordings',version:'1.0.0',description:'Local Twitch dock adapter for OBS'},parametersSchema:[],
 onLoad(){
  server=http.createServer(handle);
  server.on('error',()=>api.logger.warn('Multichat cannot bind loopback port 18765'));
  server.listen(18765,'127.0.0.1');
  void refresh();off=api.events.onTriggered(receive);
  timer=setInterval(()=>{if(!fallback.size)void refresh();for(const r of clients)r.write(': ping\n\n')},20000);
 },
 onUnload(){clearInterval(timer);off?.();for(const r of clients)r.end();clients.clear();server?.close();recent.length=0}
};

