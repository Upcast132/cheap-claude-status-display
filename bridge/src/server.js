import http from 'node:http';

export function createServer({ getData, token = '' }) {
  const cors = {
    'access-control-allow-origin': '*',
    'access-control-allow-methods': 'GET, OPTIONS',
  };
  return http.createServer((req, res) => {
    const url = new URL(req.url, 'http://localhost');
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
    res.writeHead(200, {
      ...cors,
      'content-type': 'application/json',
      'cache-control': 'no-store',
    });
    res.end(JSON.stringify(data));
  });
}
