// OUSWISFLIX: the app's own server (Cloudflare Workers). The keys of Gemini, Groq, OpenRouter, SubDL and Subsource live
// here as the worker's secrets, never in the app: the TV asks this server, which asks the service with its key and
// gives the answer back with no key in it. Only the requests the app makes are taken; anything else is turned down.
//   POST /gemini/v1beta/models/<model>:generateContent   Gemini's request as the app builds it; the chain runs here:
//        Gemini, then Groq, then OpenRouter (free models only), the same question; the answer in Gemini's shape
//        (oxBy / oxAfter say who answered, for the app's log)
//   POST /groq/openai/v1/chat/completions, /openrouter/api/v1/chat/completions   one of them alone (the app asks this
//        when Gemini is resting on the TV)
//   GET  /subdl/api/v1/subtitles?...                          SubDL's list (the key added here, taken out of the answer)
//   GET  /subsource/api/v1/movies/search?..., /subsource/api/v1/subtitles?..., /subsource/api/v1/subtitles/<id>/download
//   GET  /health                                              which keys the server has (yes or no, never a value)
//   GET  /admin/stats, POST /admin/block?device=, POST /admin/unblock?device=   the owner's (ADMIN_TOKEN)
// Every request carries the TV's own id (X-OX-Device, 32 hex letters, made once on the TV). Limits (the Limits Durable
// Object): a day's requests per TV (DEVICE_DAILY), and a day's calls per service
// (GEMINI_DAILY, GROQ_DAILY, OPENROUTER_DAILY, SUBDL_DAILY, SUBSOURCE_DAILY); a stopped TV is turned down. The day is
// UTC's (a new one at 03:00 in Riyadh). No key, and no TV's whole id, is ever logged.

const GEMINI_M = ["gemini-2.5-flash-lite", "gemini-2.0-flash", "gemini-flash-latest", "gemini-2.5-flash"];
const GROQ_M = ["openai/gpt-oss-120b", "llama-3.3-70b-versatile", "openai/gpt-oss-20b"];
const OR_M = ["z-ai/glm-5.3:free", "nvidia/nemotron-3-ultra-550b-a55b:free", "openrouter/free"];
const ALT = [
  { name: "groq", base: (e) => e.GROQ_BASE || "https://api.groq.com", path: "/openai/v1/chat/completions", key: "GROQ_API_KEY", models: GROQ_M },
  { name: "openrouter", base: (e) => e.OPENROUTER_BASE || "https://openrouter.ai", path: "/api/v1/chat/completions", key: "OPENROUTER_API_KEY", models: OR_M },
];
const SECRETS = ["GEMINI_API_KEY", "GROQ_API_KEY", "OPENROUTER_API_KEY", "SUBDL_API_KEY", "SUBSOURCE_API_KEY", "ADMIN_TOKEN"];
export const DEFAULTS = { DEVICE_DAILY: 800, GEMINI_DAILY: 4000, GROQ_DAILY: 4000, OPENROUTER_DAILY: 900, SUBDL_DAILY: 3000, SUBSOURCE_DAILY: 3000 };
const MAX_BODY = 128 * 1024;
const geminiBase = (e) => e.GEMINI_BASE || "https://generativelanguage.googleapis.com";
const subdlBase = (e) => e.SUBDL_BASE || "https://api.subdl.com";
const subsourceBase = (e) => e.SUBSOURCE_BASE || "https://api.subsource.net";

// each model that is resting (its allowance spent, busy) or gone, in this copy of the worker: best effort
const rest = new Map(), gone = new Set(), provRest = new Map();
const now = () => Date.now();
export function forgetRests() { rest.clear(); gone.clear(); provRest.clear(); } // (tests: each case from a fresh copy)

function json(status, obj, extra) {
  return new Response(JSON.stringify(obj), { status, headers: { "content-type": "application/json; charset=utf-8", "cache-control": "no-store", ...(extra || {}) } });
}
const err = (status, message) => json(status, { error: { code: status, message } });
// no key ever goes back: any secret's value taken out of an answer's text
function scrub(env, text) {
  for (const n of SECRETS) { const v = env[n]; if (v && v.length >= 6 && text.includes(v)) text = text.split(v).join(""); }
  return text;
}
const short = (dev) => dev.slice(0, 6);

async function up(url, init, ms) {
  const ac = new AbortController(); const t = setTimeout(() => ac.abort(), ms);
  try { const r = await fetch(url, { ...init, signal: ac.signal }); const body = await r.text(); return { status: r.status, body }; }
  catch (e) { return { status: 0, body: "" }; }
  finally { clearTimeout(t); }
}

// ---- the limits (the Durable Object) ----
async function lim(env, path, data) {
  const id = env.LIMITS.idFromName("all");
  const r = await env.LIMITS.get(id).fetch("https://limits" + path, { method: "POST", body: JSON.stringify(data || {}) });
  return r.json();
}
const use = async (env, svc) => (await lim(env, "/use", { svc })).ok;

// ---- the AI chain ----
// Gemini's request read once: its words (the system's apart), how warm, how long, and whether JSON is asked (its schema
// then written into the question: the others are given the same shape to answer in). As the app's core/aichain.c.
function readRequest(rq) {
  const parts = [];
  for (const c of rq.contents || []) for (const p of (c && c.parts) || []) if (p && typeof p.text === "string") parts.push(p.text);
  let text = parts.join("\n\n");
  const si = rq.systemInstruction || rq.system_instruction;
  const sys = si && si.parts && si.parts[0] && typeof si.parts[0].text === "string" ? si.parts[0].text : null;
  const gc = rq.generationConfig || {};
  const temp = typeof gc.temperature === "number" ? gc.temperature : 0.3;
  const maxTok = typeof gc.maxOutputTokens === "number" ? gc.maxOutputTokens : 0;
  const isJson = typeof gc.responseMimeType === "string" && gc.responseMimeType.includes("json");
  if (isJson) text += "\n\nReply with valid JSON only: no code fences, no other words." + (gc.responseSchema ? " Its shape (this JSON schema): " + JSON.stringify(gc.responseSchema) : "");
  return { text, sys, temp, maxTok, isJson };
}
// the answer's text alone: no thinking, no code fences; JSON asked: from its first bracket to its last
export function answerText(s, isJson) {
  if (typeof s !== "string") return null;
  const e = s.indexOf("</think>"); if (e >= 0) s = s.slice(e + 8);
  let t = s.trimStart();
  if (isJson) { const a = t.search(/[\[{]/); if (a >= 0) { const close = t[a] === "[" ? "]" : "}"; const b = t.lastIndexOf(close); if (b > a) t = t.slice(a, b + 1); } }
  else if (t.startsWith("```")) { const nl = t.indexOf("\n"); const end = nl >= 0 ? t.indexOf("```", nl) : -1; if (nl >= 0 && end >= 0) t = t.slice(nl + 1, end); }
  t = t.trimEnd(); return t ? t : null;
}
function geminiShape(text, by, after) {
  return { candidates: [{ content: { parts: [{ text }], role: "model" }, finishReason: "STOP" }], oxBy: by, oxAfter: after || "" };
}
function geminiHasText(body) {
  try { const r = JSON.parse(body); const ps = r.candidates[0].content.parts; return ps.some((p) => typeof p.text === "string" && p.text && !p.thought); } catch (e) { return false; }
}
function modelNow(p) { const t = now(); for (const m of p.models) { const k = p.name + "|" + m; if (!gone.has(k) && t >= (rest.get(k) || 0)) return m; } return null; }
function restAfter(p, m, st, body) {
  const k = p.name + "|" + m, t = now();
  if (st === 404) gone.add(k);
  else if (st === 401 || st === 403 || st === 402) provRest.set(p.name, t + 3600e3);
  else if (st === 429) { const day = /per day|PerDay|daily/.test(body || ""); rest.set(k, t + (day ? 3600e3 : 65e3)); }
  else if (st === 400) rest.set(k, t + 600e3);
  else rest.set(k, t + 30e3);
}
function altBody(p, m, q) {
  const msgs = []; if (q.sys) msgs.push({ role: "system", content: q.sys }); msgs.push({ role: "user", content: q.text });
  const b = { model: m, messages: msgs, temperature: q.temp }; if (q.maxTok > 0) b.max_tokens = q.maxTok;
  if (p.name === "groq" && m.startsWith("openai/gpt-oss")) b.reasoning_effort = "low"; // (its thinking short: the TV waits)
  return JSON.stringify(b);
}
async function askOthers(env, q, until) {
  for (const p of ALT) {
    if (!env[p.key] || now() < (provRest.get(p.name) || 0)) continue;
    for (;;) {
      const left = (until || Infinity) - now(); if (left < 8e3) return null; // (no time left for the TV waiting on it)
      const m = modelNow(p); if (!m) break;
      if (!(await use(env, p.name))) break; // (this service's day is spent: the next one)
      const r = await up(p.base(env) + p.path, { method: "POST", headers: { "content-type": "application/json", authorization: "Bearer " + env[p.key] }, body: altBody(p, m, q) }, Math.min(45000, left));
      if (r.status === 200) {
        let c = null; try { c = JSON.parse(r.body).choices[0].message.content; } catch (e) {}
        const t = answerText(c, q.isJson); if (t) return { name: p.name, model: m, text: t };
        console.log(`proxy: ${p.name} (${m}): an empty answer`); rest.set(p.name + "|" + m, now() + 60e3); continue;
      }
      console.log(`proxy: ${p.name} (${m}): ${r.status}`); restAfter(p, m, r.status, r.body);
      if (now() < (provRest.get(p.name) || 0)) break;
    }
  }
  return null;
}
// Gemini's request for another of its models: thinking settings only where that model takes them (2.0 refuses them)
export function geminiBodyFor(rq, model) {
  if (/2\.5|latest/.test(model) || !rq.generationConfig || !rq.generationConfig.thinkingConfig) return JSON.stringify(rq);
  const c = JSON.parse(JSON.stringify(rq)); delete c.generationConfig.thinkingConfig; return JSON.stringify(c);
}
const CHAIN_MS = 75e3; // (the TV waits 90 s for the Story World's bonds, its longest: the answer back before it gives up)
// every Gemini model first, the one the TV asked for at the head (each has an allowance of its own, and answers best:
// as the app did itself before 1.5.5), then Groq, then OpenRouter. An answer of Gemini's with no words in it (its
// thinking took it all) counts as no answer
async function geminiChain(env, model, bodyText, rq) {
  const t0 = now(), until = t0 + CHAIN_MS; let gst = 0, gbody = "", gfrom = "", asked = 0;
  if (env.GEMINI_API_KEY) {
    for (const m of [model, ...GEMINI_M.filter((x) => x !== model)]) {
      const k = "gemini|" + m; if (gone.has(k) || now() < (rest.get(k) || 0)) continue;
      const left = until - now(); if (left < 8e3) break;
      if (!(await use(env, "gemini"))) { if (!asked) { gst = 429; gfrom = "Gemini's day spent"; gbody = JSON.stringify({ error: { code: 429, message: "the app's Gemini allowance for today is spent (PerDay)" } }); } break; }
      const r = await up(`${geminiBase(env)}/v1beta/models/${m}:generateContent`, { method: "POST", headers: { "content-type": "application/json", "x-goog-api-key": env.GEMINI_API_KEY }, body: m === model ? bodyText : geminiBodyFor(rq, m) }, Math.min(40000, left));
      asked++;
      if (r.status === 200 && geminiHasText(r.body)) {
        if (m === model) return new Response(scrub(env, r.body), { status: 200, headers: { "content-type": "application/json; charset=utf-8" } });
        let o = null; try { o = JSON.parse(r.body); } catch (e) {}
        console.log(`proxy: answered by gemini ${m} after ${gfrom}`);
        if (o) { o.oxBy = "gemini " + m; o.oxAfter = gfrom; return new Response(scrub(env, JSON.stringify(o)), { status: 200, headers: { "content-type": "application/json; charset=utf-8" } }); }
      }
      if (r.status === 404 && asked === 1) return new Response(scrub(env, r.body), { status: 404, headers: { "content-type": "application/json; charset=utf-8" } }); // (the model asked for gone: the TV asks its next one)
      gst = r.status; gbody = r.body; gfrom = r.status === 200 ? `Gemini ${m} gave no words` : r.status ? `Gemini ${m} ${r.status}` : `Gemini ${m} no answer`;
      console.log(`proxy: gemini ${m}: ${r.status}${r.status === 200 ? " (no words)" : ""}`);
      if (r.status === 404) gone.add(k);
      else if (r.status === 401 || r.status === 403) break; // (the key refused: another model won't take it either)
      else if (r.status === 429) rest.set(k, now() + (/PerDay|per day|daily|quota/i.test(r.body || "") ? 3600e3 : 65e3));
      else rest.set(k, now() + (r.status === 0 ? 30e3 : 20e3));
    }
  } else { gst = 429; gfrom = "Gemini not asked"; gbody = JSON.stringify({ error: { code: 429, message: "the app's Gemini allowance for today is spent (PerDay)" } }); }
  if (!gfrom) { gst = 429; gfrom = "every Gemini model resting"; gbody = JSON.stringify({ error: { code: 429, message: "every Gemini model is resting" } }); }
  const a = await askOthers(env, readRequest(rq), until);
  if (a) { console.log(`proxy: answered by ${a.name} (${a.model}) after ${gfrom}`); return json(200, geminiShape(a.text, `${a.name} ${a.model}`, gfrom)); }
  console.log(`proxy: none of the others answered (after ${gfrom})`); // (Gemini's own answer back, a refusal as it came: the TV rests its model, or waits)
  return new Response(scrub(env, gbody || JSON.stringify({ error: { code: gst || 503, message: "no answer" } })), { status: gst || 503, headers: { "content-type": "application/json; charset=utf-8" } });
}
async function oneOther(env, p, bodyText) {
  if (!env[p.key]) return err(503, "no key on the server");
  if (!(await use(env, p.name))) return err(429, `the app's ${p.name} allowance for today is spent (PerDay)`);
  const r = await up(p.base(env) + p.path, { method: "POST", headers: { "content-type": "application/json", authorization: "Bearer " + env[p.key] }, body: bodyText }, 45000);
  console.log(`proxy: ${p.name} alone: ${r.status}`);
  return new Response(scrub(env, r.body || JSON.stringify({ error: { message: "no answer" } })), { status: r.status || 502, headers: { "content-type": "application/json; charset=utf-8" } });
}

// ---- the subtitles ----
const IMDB = /^tt\d{5,10}$/, NUM = /^\d{1,4}$/, ID = /^[A-Za-z0-9_-]{1,40}$/;
const NAME = /^[^\u0000-\u001f\u007f]{1,150}$/u, YEAR = /^(19|20|21)\d\d$/, TMDB = /^\d{1,9}$/; // (a work with no IMDb number: by its name and year, or its TMDB number)
function onlyParams(u, allowed) { // every parameter known and its value of the right shape, else null
  const out = new URLSearchParams();
  for (const [k, v] of u.searchParams) { const re = allowed[k]; if (!re || !re.test(v)) return null; out.set(k, v); }
  return out;
}
async function passText(env, r) {
  return new Response(scrub(env, r.body || "{}"), { status: r.status || 502, headers: { "content-type": "application/json; charset=utf-8" } });
}
async function subdl(env, u) {
  const q = onlyParams(u, { imdb_id: IMDB, film_name: NAME, year: YEAR, tmdb_id: TMDB, type: /^(movie|tv)$/, season_number: NUM, episode_number: NUM, languages: /^(AR|EN|AR,EN|EN,AR)$/, subs_per_page: /^([1-9]|[12]\d|30)$/ });
  if (!q || !(q.get("imdb_id") || q.get("film_name") || q.get("tmdb_id")) || !q.get("type")) return err(400, "not a request the app makes");
  if (!env.SUBDL_API_KEY) return err(503, "no key on the server");
  if (!(await use(env, "subdl"))) return err(429, "the app's SubDL allowance for today is spent (PerDay)");
  const r = await up(`${subdlBase(env)}/api/v1/subtitles?api_key=${encodeURIComponent(env.SUBDL_API_KEY)}&${q}`, { method: "GET" }, 15000);
  console.log(`proxy: subdl: ${r.status}`); return passText(env, r);
}
async function subsource(env, u, rest3) {
  if (!env.SUBSOURCE_API_KEY) return err(503, "no key on the server");
  let target;
  if (rest3 === "movies/search") {
    const q = onlyParams(u, { searchType: /^(imdb|text)$/, imdb: IMDB, q: NAME, season: NUM });
    if (!q || !(q.get("searchType") === "imdb" ? q.get("imdb") && !q.get("q") : q.get("q") && !q.get("imdb"))) return err(400, "not a request the app makes");
    target = `/api/v1/movies/search?${q}`;
  } else if (rest3 === "subtitles") {
    const q = onlyParams(u, { movieId: ID, language: /^(arabic|english)$/, limit: /^([1-9]\d?|100)$/ }); if (!q || !q.get("movieId")) return err(400, "not a request the app makes");
    target = `/api/v1/subtitles?${q}`;
  } else { const m = /^subtitles\/([A-Za-z0-9_-]{1,40})\/download$/.exec(rest3); if (!m || [...u.searchParams].length) return err(400, "not a request the app makes"); target = `/api/v1/subtitles/${m[1]}/download`; }
  if (!(await use(env, "subsource"))) return err(429, "the app's Subsource allowance for today is spent (PerDay)");
  const headers = { "x-api-key": env.SUBSOURCE_API_KEY };
  if (target.endsWith("/download")) { // the file itself (a .zip): passed on as it comes
    const ac = new AbortController(); const t = setTimeout(() => ac.abort(), 20000);
    try { const r = await fetch(subsourceBase(env) + target, { headers, signal: ac.signal }); console.log(`proxy: subsource file: ${r.status}`);
      const buf = await r.arrayBuffer(); return new Response(buf, { status: r.status, headers: { "content-type": r.headers.get("content-type") || "application/octet-stream" } }); }
    catch (e) { return err(502, "no answer"); } finally { clearTimeout(t); }
  }
  const r = await up(subsourceBase(env) + target, { headers }, 15000); console.log(`proxy: subsource: ${r.status}`); return passText(env, r);
}

// ---- the owner's page ----
function sameText(a, b) { if (typeof a !== "string" || typeof b !== "string" || a.length !== b.length) return false; let d = 0; for (let i = 0; i < a.length; i++) d |= a.charCodeAt(i) ^ b.charCodeAt(i); return d === 0; }
async function admin(req, env, u) {
  const tok = (req.headers.get("authorization") || "").replace(/^Bearer /, "");
  if (!env.ADMIN_TOKEN || !sameText(tok, env.ADMIN_TOKEN)) return err(404, "not found");
  if (u.pathname === "/admin/stats" && req.method === "GET") return json(200, await lim(env, "/stats", {}));
  const dev = (u.searchParams.get("device") || "").toLowerCase();
  if (!/^[0-9a-f]{32}$/.test(dev)) return err(400, "a TV's id is 32 letters (0-9, a-f)");
  if (u.pathname === "/admin/block" && req.method === "POST") return json(200, await lim(env, "/block", { dev }));
  if (u.pathname === "/admin/unblock" && req.method === "POST") return json(200, await lim(env, "/unblock", { dev }));
  return err(404, "not found");
}

async function readBody(req) {
  const n = +(req.headers.get("content-length") || 0); if (n > MAX_BODY) return null;
  const t = await req.text(); if (t.length > MAX_BODY) return null; return t;
}
async function handle(req, env) {
  const u = new URL(req.url), p = u.pathname;
  if (p === "/health" && req.method === "GET") {
    const keys = {}; for (const n of SECRETS.slice(0, 5)) keys[n.split("_")[0].toLowerCase()] = !!env[n];
    return json(200, { ok: true, keys, admin: !!env.ADMIN_TOKEN });
  }
  if (p.startsWith("/admin/")) return admin(req, env, u);
  // what the app asks, and nothing else
  let route = null, m;
  if (req.method === "POST" && (m = /^\/gemini\/v1beta\/models\/([a-z0-9.-]+):generateContent$/.exec(p)) && GEMINI_M.includes(m[1]) && ![...u.searchParams].length) route = { kind: "gemini", model: m[1] };
  else if (req.method === "POST" && p === "/groq/openai/v1/chat/completions" && ![...u.searchParams].length) route = { kind: "alt", p: ALT[0] };
  else if (req.method === "POST" && p === "/openrouter/api/v1/chat/completions" && ![...u.searchParams].length) route = { kind: "alt", p: ALT[1] };
  else if (req.method === "GET" && p === "/subdl/api/v1/subtitles") route = { kind: "subdl" };
  else if (req.method === "GET" && (m = /^\/subsource\/api\/v1\/(movies\/search|subtitles|subtitles\/[A-Za-z0-9_-]{1,40}\/download)$/.exec(p))) route = { kind: "subsource", rest: m[1] };
  if (!route) return err(404, "not found");
  const dev = (req.headers.get("x-ox-device") || "").toLowerCase();
  if (!/^[0-9a-f]{32}$/.test(dev)) return err(400, "not the app");
  let bodyText = null, rq = null;
  if (req.method === "POST") {
    bodyText = await readBody(req); if (bodyText === null) return err(413, "too long");
    try { rq = JSON.parse(bodyText); } catch (e) { return err(400, "not JSON"); }
    if (!rq || typeof rq !== "object" || Array.isArray(rq)) return err(400, "not a request the app makes");
    if (route.kind === "gemini") {
      if (!Object.keys(rq).every((k) => ["contents", "generationConfig", "systemInstruction", "system_instruction"].includes(k)) || !Array.isArray(rq.contents) || !rq.contents.length) return err(400, "not a request the app makes");
    } else {
      if (!Object.keys(rq).every((k) => ["model", "messages", "temperature", "max_tokens", "reasoning_effort"].includes(k)) || !route.p.models.includes(rq.model) || !Array.isArray(rq.messages) || !rq.messages.length) return err(400, "not a request the app makes");
    }
  }
  const t = await lim(env, "/take", { dev });
  if (!t.ok) { console.log(`proxy: TV ${short(dev)}: ${t.code} (${t.why})`); return err(t.code, t.message); }
  if (route.kind === "gemini") return geminiChain(env, route.model, bodyText, rq);
  if (route.kind === "alt") return oneOther(env, route.p, bodyText);
  if (route.kind === "subdl") return subdl(env, u);
  return subsource(env, u, route.rest);
}

export default {
  async fetch(req, env, ctx) {
    try { return await handle(req, env); }
    catch (e) { console.log("proxy: a fault: " + (e && e.message ? e.message.slice(0, 120) : "?")); return err(500, "server fault"); }
  },
};

// ---- the day's counts and the stopped TVs: one Durable Object for the whole app ----
const num = (v, d) => { const n = parseInt(v, 10); return Number.isFinite(n) && n >= 0 ? n : d; };
export class Limits {
  constructor(state, env) { this.s = state.storage; this.env = env; this.day = null; }
  async roll(day) { // a new day: yesterday's counts gone (the stopped TVs stay)
    if (this.day === day) return;
    if ((await this.s.get("day")) !== day) {
      const all = await this.s.list(); const old = [...all.keys()].filter((k) => k !== "day" && !k.startsWith("b|") && !k.startsWith(day + "|"));
      for (let i = 0; i < old.length; i += 128) await this.s.delete(old.slice(i, i + 128));
      await this.s.put("day", day);
    }
    this.day = day;
  }
  async fetch(req) {
    const u = new URL(req.url); let q = {}; try { q = await req.json(); } catch (e) {}
    const day = new Date().toISOString().slice(0, 10); await this.roll(day);
    const k = (t, id) => `${day}|${t}|${id}`, get = async (key) => (await this.s.get(key)) || 0, env = this.env;
    const out = (o) => new Response(JSON.stringify(o), { headers: { "content-type": "application/json" } });
    if (u.pathname === "/take") {
      const dev = String(q.dev || "");
      if (await this.s.get("b|" + dev)) return out({ ok: false, code: 403, why: "stopped", message: "this TV is stopped by the app's owner" });
      const dn = await get(k("d", dev)), tot = await get(k("t", "all"));
      if (dn >= num(env.DEVICE_DAILY, DEFAULTS.DEVICE_DAILY)) return out({ ok: false, code: 429, why: "TV's day", message: "this TV's daily limit is reached (PerDay)" });
      await this.s.put({ [k("d", dev)]: dn + 1, [k("t", "all")]: tot + 1 });
      return out({ ok: true });
    }
    if (u.pathname === "/use") {
      const svc = String(q.svc || ""); const cap = num(env[svc.toUpperCase() + "_DAILY"], DEFAULTS[svc.toUpperCase() + "_DAILY"] || 0);
      const n = await get(k("s", svc)); if (n >= cap) return out({ ok: false });
      await this.s.put(k("s", svc), n + 1); return out({ ok: true });
    }
    if (u.pathname === "/stats") {
      const all = await this.s.list(); const services = {}, devs = [], blocked = [];
      for (const [key, v] of all) {
        if (key.startsWith("b|")) { blocked.push(key.slice(2)); continue; }
        const [d, t, id] = key.split("|"); if (d !== day) continue;
        if (t === "s") services[id] = v; else if (t === "d") devs.push({ device: id, requests: v });
      }
      devs.sort((a, b) => b.requests - a.requests);
      const limits = {}; for (const n of Object.keys(DEFAULTS)) limits[n] = num(env[n], DEFAULTS[n]);
      return out({ day, requests: await get(k("t", "all")), devices: devs.length, services, top: devs.slice(0, 20), blocked, limits });
    }
    if (u.pathname === "/block") { await this.s.put("b|" + q.dev, Date.now()); return out({ ok: true, blocked: q.dev }); }
    if (u.pathname === "/unblock") { await this.s.delete("b|" + q.dev); return out({ ok: true, unblocked: q.dev }); }
    return out({ ok: false });
  }
}
