// mqtt.js
// A minimal MQTT 3.1.1 client, over WebSocket, for Cloudflare Workers.
// It does only what the bot needs: connect, read the "retained" messages of some topics,
// publish (QoS 1, retained) and disconnect. Every bot command opens and closes a connection.
//
// Why hand-written: Node MQTT libraries use TCP sockets, which Workers do not have,
// while the WebSocket to the broker (port 8084, like the web page) works.

const enc = new TextEncoder();
const dec = new TextDecoder();

function str(s) {
  const b = enc.encode(s);
  return [b.length >> 8, b.length & 255, ...b];
}

function packet(type, body) {
  // "Variable" length: 7 bits per byte, the high bit says whether another byte follows
  const len = [];
  let n = body.length;
  do { let d = n % 128; n = Math.floor(n / 128); if (n > 0) d |= 128; len.push(d); } while (n > 0);
  return new Uint8Array([type, ...len, ...body]);
}

export class Mqtt {
  constructor(ws) {
    this.ws = ws;
    this.buf = new Uint8Array(0);
    this.retained = new Map();     // topic -> text (the last one received)
    this.waiters = [];             // { type, id, resolve }
    this.nextId = 1;
    this.closed = false;
    ws.addEventListener("message", (e) => this.onData(e.data));
    ws.addEventListener("close", () => { this.closed = true; });
  }

  static async connect({ url, username, password, clientId, timeoutMs = 5000 }) {
    const resp = await fetch(url.replace(/^wss:/, "https:"), {
      headers: { Upgrade: "websocket", "Sec-WebSocket-Protocol": "mqtt" },
    });
    const ws = resp.webSocket;
    if (!ws) throw new Error(`broker websocket refused (${resp.status})`);
    ws.accept();
    const c = new Mqtt(ws);
    const flags = 0x80 | 0x40 | 0x02;          // username, password, clean session
    c.send(packet(0x10, [...str("MQTT"), 4, flags, 0, 30, ...str(clientId), ...str(username), ...str(password)]));
    const ack = await c.wait(0x20, null, timeoutMs);
    if (ack[1] !== 0) throw new Error(`broker login refused (code ${ack[1]})`);
    return c;
  }

  send(bytes) { this.ws.send(bytes); }

  onData(data) {
    const chunk = typeof data === "string" ? enc.encode(data) : new Uint8Array(data);
    const all = new Uint8Array(this.buf.length + chunk.length);
    all.set(this.buf); all.set(chunk, this.buf.length);
    this.buf = all;
    // A WebSocket message can hold several packets, or a piece of one
    for (;;) {
      if (this.buf.length < 2) return;
      let len = 0, mul = 1, i = 1, b;
      do {
        if (i >= this.buf.length) return;
        b = this.buf[i++]; len += (b & 127) * mul; mul *= 128;
      } while (b & 128);
      if (this.buf.length < i + len) return;
      this.onPacket(this.buf[0], this.buf.slice(i, i + len));
      this.buf = this.buf.slice(i + len);
    }
  }

  onPacket(header, body) {
    const type = header & 0xf0;
    if (type === 0x30) {                        // PUBLISH received (we subscribe with QoS 0)
      const tlen = (body[0] << 8) | body[1];
      const topic = dec.decode(body.slice(2, 2 + tlen));
      const qos = (header >> 1) & 3;
      const start = 2 + tlen + (qos > 0 ? 2 : 0);
      this.retained.set(topic, dec.decode(body.slice(start)));
      return;
    }
    const id = body.length >= 2 ? (body[0] << 8) | body[1] : null;
    const w = this.waiters.findIndex((x) => x.type === type && (x.id === null || x.id === id));
    if (w >= 0) { this.waiters[w].resolve(type === 0x20 ? body : body); this.waiters.splice(w, 1); }
  }

  wait(type, id, timeoutMs) {
    return new Promise((resolve, reject) => {
      const t = setTimeout(() => reject(new Error("broker timeout")), timeoutMs);
      this.waiters.push({ type, id, resolve: (v) => { clearTimeout(t); resolve(v); } });
    });
  }

  // Subscribes and waits for the retained messages. Returns a Map topic -> text (non-empty topics only).
  // Exits early if all the exact topics (without + or #) have arrived.
  async read(topics, waitMs = 1200) {
    const id = this.nextId++;
    const body = [id >> 8, id & 255];
    for (const t of topics) body.push(...str(t), 0);
    this.send(packet(0x82, body));
    const ack = await this.wait(0x90, id, 5000);
    // SUBACK: one code per topic after the id; 0x80 = subscription refused (e.g. broker permissions)
    if (ack.slice(2).some((code) => code === 0x80)) throw new Error("subscription refused");
    const exact = topics.filter((t) => !/[+#]/.test(t));
    const wildcard = exact.length !== topics.length;
    const until = Date.now() + waitMs;
    while (Date.now() < until) {
      if (!wildcard && exact.every((t) => this.retained.has(t))) break;
      await new Promise((r) => setTimeout(r, 50));
    }
    const out = new Map();
    for (const [t, v] of this.retained) if (v) out.set(t, v);
    return out;
  }

  // true if the topic arrived from the broker (even empty, that is deleted on purpose)
  received(topic) { return this.retained.has(topic); }

  // Publishes retained with QoS 1 and waits for the broker's confirmation
  async publish(topic, text) {
    const id = this.nextId++;
    this.send(packet(0x33, [...str(topic), id >> 8, id & 255, ...enc.encode(text)]));
    await this.wait(0x40, id, 5000);
  }

  close() {
    try { this.send(packet(0xe0, [])); this.ws.close(1000, "bye"); } catch { /* already closed */ }
  }
}
