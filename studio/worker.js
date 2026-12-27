// Same-scope, versioned asset cache. Never cache requests containing user data.
const root = new URL('./',self.location.href);
const prefix = 'sentctf-studio:'+root.pathname+':';
const version = prefix+'@@hash@@';
const paths = @@files@@.map(name=>new URL(name,root).href);
self.addEventListener('install',event=>{
  event.waitUntil(caches.open(version).then(cache=>cache.addAll(paths.map(url=>new Request(url,{cache:'reload'})))));
});
self.addEventListener('activate',event=>{
  event.waitUntil((async()=>{
    for (const cache of await caches.keys()) {
      if (cache.startsWith(prefix) && cache!==version) await caches.delete(cache);
    }
    await self.clients.claim();
  })());
});
self.addEventListener('fetch',event=>{
  const request=event.request;
  if(request.method!=='GET' || request.headers.has('Range')) return;
  const url=new URL(request.url);
  url.hash='';
  if(url.href===root.href) url.pathname+='index.html';
  if(!paths.includes(url.href)) return;
  event.respondWith((async()=>{
    const cache=await caches.open(version);
    return (await cache.match(url.href)) || fetch(request);
  })());
});
