// OUSWISFLIX: the server's own code (src/worker.js) run on this machine for the emulator's test, never with a real key:
// the keys are the test's stand-ins and every service is the test's stand-in (gemini-mock.py), given by the
// environment (GEMINI_API_KEY..., GEMINI_BASE...). The Durable Object's storage is kept in memory, as the same class
// reads it on Cloudflare (get, put, delete, list). Usage: node local.mjs <port>
import http from "node:http";
import worker, { Limits, Logs } from "./src/worker.js";

const port = +process.argv[2] || 8092;
const store = new Map();
const storage = {
  async get(k) { return Array.isArray(k) ? new Map(k.map((x) => [x, store.get(x)])) : store.get(k); },
  async put(k, v) { if (typeof k === "object") for (const [a, b] of Object.entries(k)) store.set(a, b); else store.set(k, v); },
  async delete(k) { let n = 0; for (const x of Array.isArray(k) ? k : [k]) n += store.delete(x) ? 1 : 0; return Array.isArray(k) ? n : n > 0; },
  async list(o = {}) { return new Map([...store].filter(([a]) => !o.prefix || a.startsWith(o.prefix)).sort(([a], [b]) => (a < b ? -1 : 1))); },
};
const env = {};
for (const n of ["GEMINI_API_KEY", "GROQ_API_KEY", "OPENROUTER_API_KEY", "SUBDL_API_KEY", "SUBSOURCE_API_KEY", "ADMIN_TOKEN",
  "GEMINI_BASE", "GROQ_BASE", "OPENROUTER_BASE", "SUBDL_BASE", "SUBSOURCE_BASE",
  "DEVICE_DAILY", "GEMINI_DAILY", "GROQ_DAILY", "OPENROUTER_DAILY", "SUBDL_DAILY", "SUBSOURCE_DAILY"]) if (process.env[n]) env[n] = process.env[n];
const limits = new Limits({ storage }, env);
env.LIMITS = { idFromName: () => "all", get: () => ({ fetch: (u, init) => limits.fetch(new Request(u, init)) }) };
/* OUSWISFLIX: the logs the viewers send (Send to the developer): their own store, in memory too; the test's own password */
const lstore = new Map(); const lstorage = { async get(k) { return lstore.get(k); }, async put(k, v) { if (typeof k === "object") for (const [a, b] of Object.entries(k)) lstore.set(a, b); else lstore.set(k, v); },
  async delete(k) { for (const x of Array.isArray(k) ? k : [k]) lstore.delete(x); }, async list() { return new Map([...lstore]); } };
const logs = new Logs({ storage: lstorage }, env); env.LOGS = { idFromName: () => "logs", get: () => ({ fetch: (u, init) => logs.fetch(new Request(u, init)) }) };
if (!env.LOGS_PASSWORD) env.LOGS_PASSWORD = "emulator-test-logs-password-not-real";

export function serve(p) {
  return http.createServer((rq, rs) => {
    const chunks = []; rq.on("data", (c) => chunks.push(c));
    rq.on("end", async () => {
      const body = chunks.length ? Buffer.concat(chunks) : undefined;
      const headers = new Headers(); for (const [k, v] of Object.entries(rq.headers)) if (typeof v === "string") headers.set(k, v);
      const r = await worker.fetch(new Request("http://local" + rq.url, { method: rq.method, headers, body: rq.method === "GET" || rq.method === "HEAD" ? undefined : body }), env, { waitUntil() {} });
      const out = Buffer.from(await r.arrayBuffer());
      console.log(`proxy-local: ${rq.method} ${rq.url.split("?")[0]} -> ${r.status}`);
      rs.writeHead(r.status, { "content-type": r.headers.get("content-type") || "application/octet-stream", "content-length": out.length }); rs.end(out);
    });
  }).listen(p, "0.0.0.0", () => console.log(`proxy-local: the server's code on port ${p} (the test's stand-in keys and services only)`));
}
if (import.meta.url === `file://${process.argv[1]}`) serve(port);
