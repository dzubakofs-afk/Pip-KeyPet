/* Panel shell. index.html is network-first so a new page arrives; firmware files are never stored. */
const SHELL = 'pip-shell-v3';
const SHARE = 'pip-share';
const SHELL_URLS = [
  './index.html',
  './study_photo.js',
  './manifest.webmanifest',
  './icon-192.png',
  './icon-512.png',
  './icon-maskable-192.png',
  './icon-maskable-512.png',
];

self.addEventListener('install', event => {
  event.waitUntil(caches.open(SHELL).then(cache => cache.addAll(SHELL_URLS)));
  self.skipWaiting();
});

self.addEventListener('activate', event => {
  event.waitUntil((async () => {
    const keys = await caches.keys();
    await Promise.all(keys.filter(k => k.startsWith('pip-shell-') && k !== SHELL).map(k => caches.delete(k)));
    await self.clients.claim();
  })());
});

function shellPath(url) {
  const path = url.pathname;
  return path.endsWith('/') || SHELL_URLS.some(u => path.endsWith(u.replace(/^\.\//, '/')));
}

async function networkFirst(req) {
  const cache = await caches.open(SHELL);
  try {
    const res = await fetch(req);
    if (res.ok) {
      const clean = new URL(req.url);
      clean.search = '';
      cache.put(clean.pathname.endsWith('/') ? './index.html' : clean.href, res.clone());
    }
    return res;
  } catch (e) {
    return (await cache.match(req)) || (await cache.match('./index.html')) || (await cache.match('./')) || Response.error();
  }
}

async function handleShare(request) {
  const form = await request.formData();
  const cache = await caches.open(SHARE);
  const noteUrl = new URL('shared-note', self.registration.scope).href;
  const fileUrl = new URL('shared-file', self.registration.scope).href;
  const bits = [];
  for (const key of ['title', 'text', 'url']) {
    const v = form.get(key);
    if (typeof v === 'string' && v.trim()) bits.push(v.trim());
  }
  const files = form.getAll('file').filter(f => f && typeof f.arrayBuffer === 'function' && f.size);
  const images = [];
  for (const f of files) {
    const type = f.type || '';
    if (type.startsWith('image/')) images.push(f);
    else if (type.startsWith('text/') || !type) {
      try {
        const t = (await f.text()).trim();
        if (t) bits.push(t);
      } catch (e) { /* not text */ }
    }
  }
  await cache.delete(noteUrl);
  await cache.delete(fileUrl);
  const prev = await cache.match(new URL('shared-count', self.registration.scope).href);
  const nprev = prev ? +(await prev.text()) : 0;
  for (let i = 0; i < nprev; i++) await cache.delete(new URL('shared-file-' + i, self.registration.scope).href);
  if (bits.length) await cache.put(noteUrl, new Response(bits.join('\n').slice(0, 3000), {headers: {'Content-Type': 'text/plain;charset=utf-8'}}));
  for (let i = 0; i < images.length; i++) {
    const f = images[i];
    const buf = await f.arrayBuffer();
    const type = f.type || 'image/jpeg';
    await cache.put(new URL('shared-file-' + i, self.registration.scope).href, new Response(buf, {headers: {'Content-Type': type}}));
  }
  await cache.put(new URL('shared-count', self.registration.scope).href, new Response(String(images.length)));
  return Response.redirect(new URL('./?shared=1', self.registration.scope).href, 303);
}

self.addEventListener('fetch', event => {
  const url = new URL(event.request.url);
  if (event.request.method === 'POST' && /\/share\/?$/.test(url.pathname)) {
    event.respondWith(handleShare(event.request));
    return;
  }
  if (event.request.method !== 'GET' || url.origin !== self.location.origin) return;
  if (url.pathname.includes('/firmware/')) {
    event.respondWith(fetch(event.request)); /* never keep a stale firmware.js */
    return;
  }
  const fresh = event.request.mode === 'navigate' || url.pathname.endsWith('/index.html') || url.pathname.endsWith('/manifest.webmanifest');
  if (fresh || shellPath(url)) event.respondWith(fresh ? networkFirst(event.request) : caches.open(SHELL).then(c => c.match(event.request).then(hit => hit || fetch(event.request))));
});
