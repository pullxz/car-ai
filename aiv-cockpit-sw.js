// Local simulation assets only; no external requests are cached.
const CACHE="aiv-cockpit-task31-v1";
const ASSETS=["./drive-cockpit.html","./aiv-unified.js","./index.html"];
self.addEventListener("install",e=>{e.waitUntil(caches.open(CACHE).then(c=>c.addAll(ASSETS)).then(()=>self.skipWaiting()));});
self.addEventListener("activate",e=>{e.waitUntil(self.clients.claim());});
self.addEventListener("fetch",e=>{
 const u=new URL(e.request.url);
 if(e.request.method!=="GET"||u.origin!==self.location.origin)return;
 const allowed=ASSETS.some(p=>new URL(p,self.registration.scope).pathname===u.pathname);
 if(!allowed)return;
 e.respondWith(caches.open(CACHE).then(async c=>{
  try{const r=await fetch(e.request);if(r.ok)await c.put(e.request,r.clone());return r;}
  catch(err){return (await c.match(e.request,{ignoreSearch:true}))||Response.error();}
 }));
});
