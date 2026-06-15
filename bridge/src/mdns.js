import os from 'node:os';
import makeMdns from 'multicast-dns';

export function mdnsAnswerFor(question, name, ip) {
  if (question.name === name && (question.type === 'A' || question.type === 'ANY')) {
    return { name, type: 'A', ttl: 120, data: ip };
  }
  return null;
}

export function localIPv4() {
  for (const list of Object.values(os.networkInterfaces())) {
    for (const i of list ?? []) {
      if (i.family === 'IPv4' && !i.internal) return i.address;
    }
  }
  return '127.0.0.1';
}

export function startMdns({ name = 'claude-bridge.local', ip = localIPv4() } = {}) {
  const mdns = makeMdns();
  mdns.on('query', (query) => {
    const answers = [];
    for (const q of query.questions ?? []) {
      const a = mdnsAnswerFor(q, name, ip);
      if (a) answers.push(a);
    }
    if (answers.length) mdns.respond({ answers });
  });
  return mdns; // el caller puede mdns.destroy()
}
