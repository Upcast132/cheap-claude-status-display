import http from 'node:http';

export const isLoopback = (addr) =>
  addr === '127.0.0.1' || addr === '::1' || addr === '::ffff:127.0.0.1';

export function createServer({ getData, token = '', onHook = () => {}, onClient = () => {} }) {
  const cors = {
    'access-control-allow-origin': '*',
    'access-control-allow-methods': 'GET, OPTIONS',
  };
  return http.createServer((req, res) => {
    const url = new URL(req.url, 'http://localhost');

    // Endpoint de hooks del LED: recibe { session_id, state }. SOLO loopback.
    if (url.pathname === '/hook') {
      if (req.method !== 'POST') {
        res.writeHead(405, { 'content-type': 'text/plain', allow: 'POST' });
        return res.end('method not allowed');
      }
      if (!isLoopback(req.socket.remoteAddress)) {
        res.writeHead(403, { 'content-type': 'text/plain' });
        return res.end('forbidden');
      }
      let body = '';
      req.on('data', (c) => { body += c; if (body.length > 4096) req.destroy(); });
      req.on('end', () => {
        try {
          const { session_id, state } = JSON.parse(body);
          onHook(session_id, state);
          res.writeHead(204);
          res.end();
        } catch {
          res.writeHead(400, { 'content-type': 'text/plain' });
          res.end('bad request');
        }
      });
      return;
    }

    if (url.pathname !== '/data.json') {
      res.writeHead(404, { 'content-type': 'text/plain' });
      return res.end('not found');
    }
    if (req.method === 'OPTIONS') {
      res.writeHead(204, cors);
      return res.end();
    }
    if (req.method !== 'GET') {
      res.writeHead(405, { ...cors, 'content-type': 'text/plain', allow: 'GET, OPTIONS' });
      return res.end('method not allowed');
    }
    if (token && url.searchParams.get('k') !== token) {
      res.writeHead(401, { 'content-type': 'text/plain' });
      return res.end('unauthorized');
    }
    const data = getData();
    if (!data) {
      res.writeHead(503, { 'content-type': 'text/plain' });
      return res.end('no data yet');
    }
    onClient(req.socket.remoteAddress);   // recordar la IP del CYD (para el push del LED)
    res.writeHead(200, {
      ...cors,
      'content-type': 'application/json',
      'cache-control': 'no-store',
    });
    res.end(JSON.stringify(data));
  });
}
