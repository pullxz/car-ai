// Local simulation assets only; no external requests are cached.
const CACHE="aiv-drive-round14-restore";
const ASSETS=["./drive-cockpit.html","./aiv-unified.js","./index.html"];
self.addEventListener("install",e=>{e.waitUntil(caches.open(CACHE).then(c=>c.addAll(ASSETS)).then(()=>self.skipWaiting()));});
self.addEventListener("activate",e=>{e.waitUntil(caches.keys().then(keys=>Promise.all(keys.filter(k=>k.startsWith("aiv-drive-round")&&k!==CACHE).map(k=>caches.delete(k)))).then(()=>self.clients.claim()));});
self.addEventListener("fetch",e=>{
 const u=new URL(e.request.url);
 if(e.request.method!=="GET"||u.origin!==self.location.origin)return;
 const allowed=ASSETS.some(p=>new URL(p,self.registration.scope).pathname===u.pathname);
 if(!allowed)return;
 e.respondWith(caches.open(CACHE).then(async c=>{
  try { const response=await fetch(e.request); if(response.ok) await c.put(e.request,response.clone()); return response; } catch(err) { const cached=await c.match(e.request,{ignoreSearch:true}); if(cached) return cached; throw err; }
 }));
});
