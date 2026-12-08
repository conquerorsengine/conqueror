// Conqueror Engine: cross-origin isolation for the multithreaded web player (SharedArrayBuffer). If the server does not send the
// Cross-Origin-Opener-Policy / Cross-Origin-Embedder-Policy headers (GitHub Pages, some game sites), this service worker adds them
// to same-origin responses. The loader (loader.js) registers it and reloads the page once.
self.addEventListener("install", () => self.skipWaiting());
self.addEventListener("activate", (event) => event.waitUntil(self.clients.claim()));

self.addEventListener("fetch", (event) => {
  const request = event.request;
  if (request.cache === "only-if-cached" && request.mode !== "same-origin") return;
  event.respondWith(
    fetch(request).then((response) => {
      if (response.status === 0) return response;
      const headers = new Headers(response.headers);
      headers.set("Cross-Origin-Opener-Policy", "same-origin");
      headers.set("Cross-Origin-Embedder-Policy", "require-corp");
      headers.set("Cross-Origin-Resource-Policy", "cross-origin");
      return new Response(response.body, { status: response.status, statusText: response.statusText, headers });
    }).catch((e) => { console.error(e); return Response.error(); })
  );
});
