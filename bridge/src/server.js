import http from 'node:http';

export function createServer({ getData, token = '' }) {
  return http.createServer((req, res) => {
    const url = new URL(req.url, 'http://localhost');
    if (url.pathname !== '/data.json') {
      res.writeHead(404, { 'content-type': 'text/plain' });
      return res.end('not found');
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
      'content-type': 'application/json',
      'access-control-allow-origin': '*',
      'cache-control': 'no-store',
    });
    res.end(JSON.stringify(data));
  });
}
