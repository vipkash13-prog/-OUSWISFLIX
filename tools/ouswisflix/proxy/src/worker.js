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
//   POST /logs (a TV's log, its viewer pressed Send to the developer: a 6-letter code back), GET /logs and POST /logs/read
//   (the owner's page: the code and LOGS_PASSWORD; the log as a file; 5 wrong passwords an hour from one address, or 20
//   from all, close it till the hour ends). Kept 7 days in the Logs Durable Object, then gone
// Every request carries the TV's own id (X-OX-Device, 32 hex letters, made once on the TV). Limits (the Limits Durable
// Object): a day's requests per TV (DEVICE_DAILY), and a day's calls per service
// (GEMINI_DAILY, GROQ_DAILY, OPENROUTER_DAILY, SUBDL_DAILY, SUBSOURCE_DAILY); a stopped TV is turned down. The day is
// UTC's (a new one at 03:00 in Riyadh). No key, and no TV's whole id, is ever logged.
// OUSWISFLIX: a TV's id is made on the TV, so anyone can make up many: the TVs first seen today take together at most
// NEW_TVS_PCT of each service's day, so made-up ids can't spend the day of the TVs already known (each TV's first and
// last day kept, "f|<id>", till 60 days after it was last seen). No limit by address.

// the models the app may ask for (the TV's own lists: a request for another is turned down)
const GEMINI_M = ["gemini-2.5-flash-lite", "gemini-2.0-flash", "gemini-flash-latest", "gemini-2.5-flash"];
const GROQ_M = ["openai/gpt-oss-120b", "llama-3.3-70b-versatile", "openai/gpt-oss-20b"];
const OR_M = ["z-ai/glm-5.3:free", "nvidia/nemotron-3-ultra-550b-a55b:free", "openrouter/free"];
// OUSWISFLIX: the ones the server tries itself when the model asked for can't answer: without gemini-2.0-flash,
// llama-3.3-70b-versatile and nvidia/nemotron-3-ultra-550b-a55b:free, which their services answer 404 for now (gone:
// the real server's own log, 29 Dec), each such try cost the TV's wait. A TV that asks for one of them by name is
// still passed on as before (its 404 back to it)
const GONE = new Set(["gemini-2.0-flash", "llama-3.3-70b-versatile", "nvidia/nemotron-3-ultra-550b-a55b:free"]);
const GEMINI_TRY = GEMINI_M.filter((m) => !GONE.has(m));
const ALT = [
  { name: "groq", base: (e) => e.GROQ_BASE || "https://api.groq.com", path: "/openai/v1/chat/completions", key: "GROQ_API_KEY", models: GROQ_M, tries: GROQ_M.filter((m) => !GONE.has(m)) },
  { name: "openrouter", base: (e) => e.OPENROUTER_BASE || "https://openrouter.ai", path: "/api/v1/chat/completions", key: "OPENROUTER_API_KEY", models: OR_M, tries: OR_M.filter((m) => !GONE.has(m)) },
];
const SECRETS = ["GEMINI_API_KEY", "GROQ_API_KEY", "OPENROUTER_API_KEY", "SUBDL_API_KEY", "SUBSOURCE_API_KEY", "ADMIN_TOKEN", "LOGS_PASSWORD"];
export const DEFAULTS = { DEVICE_DAILY: 800, GEMINI_DAILY: 4000, GROQ_DAILY: 4000, OPENROUTER_DAILY: 900, SUBDL_DAILY: 3000, SUBSOURCE_DAILY: 3000, NEW_TVS_PCT: 30 };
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
const use = async (env, svc) => (await lim(env, "/use", { svc, dev: env.OX_DEV || "" })).ok; // (OUSWISFLIX: whose call it is: a TV's share of the service's day)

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
function modelNow(p) { const t = now(); for (const m of p.tries || p.models) { const k = p.name + "|" + m; if (!gone.has(k) && t >= (rest.get(k) || 0)) return m; } return null; }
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
// OUSWISFLIX: the services after Gemini take a short request only (Groq's free allowance answers 413 for a long one):
// past ALT_MAX letters, the longest block between <<< and >>> (a Wikipedia article, the episodes' summaries) is cut
// down to fit, its start kept; the rest of the request (the question, the list of characters) as it is
export const ALT_MAX = 12000;
export function shortFor(text) {
  if (typeof text !== "string" || text.length <= ALT_MAX) return text;
  let best = null; for (let a = text.indexOf("<<<\n"); a >= 0; a = text.indexOf("<<<\n", a + 4)) { const b = text.indexOf("\n>>>", a + 4); if (b < 0) break; if (!best || b - a > best[1] - best[0]) best = [a + 4, b]; }
  if (!best) return text;
  const keep = Math.max(0, (best[1] - best[0]) - (text.length - ALT_MAX));
  return text.slice(0, best[0]) + text.slice(best[0], best[0] + keep) + "\n[…]" + text.slice(best[1]);
}
async function askOthers(env, q, until, short) {
  if (short) q = Object.assign({}, q, { text: shortFor(q.text) });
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
// OUSWISFLIX: the Story World's names: the TV waits 25 s for them, so each Gemini model gets 10 s at most (a model that
// Google keeps busy no longer holds the answer past the TV's wait); every other request as before
const NAMES_TRY_MS = 10e3;
// OUSWISFLIX: the Story World's bonds (the TV waits 90 s): each Gemini model 20 s at most, Gemini's turn ending with 30 s
// left for the services after it (so a busy Google no longer uses up the TV's whole wait), and those services sent the
// request cut down (shortFor). Every other request (the subtitles' and the descriptions' translation) as before
const BONDS_TRY_MS = 20e3, OTHERS_MS = 30e3;
// OUSWISFLIX: the subtitles' translation (the TV waits 45 s): the whole answer within 40 s, each Gemini model 12 s at most,
// Gemini's turn ending at 25 s so 15 s are left for the services after it (sent the request whole). Others as before
const SUBS_CHAIN_MS = 40e3, SUBS_TRY_MS = 12e3, SUBS_OTHERS_MS = 15e3;
const isSubs = (rq) => (rq.contents || []).some((c) => ((c && c.parts) || []).some((p) => p && typeof p.text === "string" && p.text.startsWith("You translate film, TV and anime subtitles into Arabic")));
const isBonds = (rq) => (rq.contents || []).some((c) => ((c && c.parts) || []).some((p) => p && typeof p.text === "string" && p.text.includes("Reply with two lists. first:")));
const isNames = (rq) => (rq.contents || []).some((c) => ((c && c.parts) || []).some((p) => p && typeof p.text === "string" && p.text.includes("For every one, reply with: i; name:")));
async function geminiChain(env, model, bodyText, rq) {
  const t0 = now(), subs = isSubs(rq), until = t0 + (subs ? SUBS_CHAIN_MS : CHAIN_MS), bonds = isBonds(rq), tryMs = isNames(rq) ? NAMES_TRY_MS : bonds ? BONDS_TRY_MS : subs ? SUBS_TRY_MS : 40000, gUntil = until - (ALT.some((p) => env[p.key]) ? (bonds ? OTHERS_MS : subs ? SUBS_OTHERS_MS : 0) : 0); let gst = 0, gbody = "", gfrom = "", asked = 0;
  if (env.GEMINI_API_KEY) {
    for (const m of [model, ...GEMINI_TRY.filter((x) => x !== model)]) {
      const k = "gemini|" + m; if (gone.has(k) || now() < (rest.get(k) || 0)) continue;
      const left = gUntil - now(); if (left < 8e3) break;
      if (!(await use(env, "gemini"))) { if (!asked) { gst = 429; gfrom = "Gemini's day spent"; gbody = JSON.stringify({ error: { code: 429, message: "the app's Gemini allowance for today is spent (PerDay)" } }); } break; }
      const r = await up(`${geminiBase(env)}/v1beta/models/${m}:generateContent`, { method: "POST", headers: { "content-type": "application/json", "x-goog-api-key": env.GEMINI_API_KEY }, body: m === model ? bodyText : geminiBodyFor(rq, m) }, Math.min(tryMs, left));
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
  const a = await askOthers(env, readRequest(rq), until, bonds);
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

/* ---- "Send to the developer" (OUSWISFLIX): a TV's log, sent only when its viewer presses the button, kept here alone
   (the Logs Durable Object) under a short code for 7 days, then gone; its keys, e-mails and addresses taken out again
   here; read back only on this server's own page with the code and the owner's password (LOGS_PASSWORD) ---- */
export const LOG_MAX = 512000, LOG_DAILY = 5, LOG_DAYS = 7;
export const PW_IP = 5, PW_ALL = 20; /* the owner's page: wrong passwords an hour, from one network address and from all of them: past either, closed till the hour ends (the right one too) */
export function logScrub(t) {
  return String(t)
    .replace(/[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}/g, "[e-mail]")
    .replace(/AIza[0-9A-Za-z_-]{20,}/g, "[key]").replace(/\b(gsk|sk-or-v1|sk|pk|rk)[-_][0-9A-Za-z_-]{16,}/g, "[key]")
    .replace(/\b(api[_-]?key|apikey|token|authKey|password|pass|secret)=[^&\s"']+/gi, "$1=[hidden]")
    .replace(/\b(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})\b/g, (m) => (m.startsWith("127.") ? m : "[address]"))
    .replace(/\b[0-9a-f]{32,}\b/gi, (m) => "[" + m.length + " hex]");
}
const LOG_ABC = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"; /* (no O 0 I 1 L: read off a TV and typed again) */
function logCode() { const b = new Uint8Array(6); crypto.getRandomValues(b); let c = ""; for (const x of b) c += LOG_ABC[x % LOG_ABC.length]; return c; }
const LOG_PAGE = (msg, st) => new Response(`<!doctype html><html lang="ar" dir="rtl"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>سجلات أوسويس فليكس</title>
<style>body{font-family:system-ui,sans-serif;background:#141414;color:#eee;max-width:520px;margin:40px auto;padding:0 16px}input,button{font-size:18px;padding:10px;margin:6px 0;width:100%;box-sizing:border-box;border-radius:10px;border:1px solid #444;background:#222;color:#eee}button{background:#e50914;border:0}p{color:#bbb}</style></head>
<body><h1>سجل من تلفزيون</h1><p>اكتب الرمز اللي وصلك من المستخدم وكلمة السر. السجل ينمسح لحاله بعد ٧ أيام من إرساله.</p>${msg ? `<p style="color:#f66">${msg}</p>` : ""}
<form method="post" action="/logs/read"><input name="code" placeholder="الرمز" autocomplete="off" autocapitalize="characters" maxlength="8" required><input name="password" type="password" placeholder="كلمة السر" required><button>نزّل السجل</button></form></body></html>`,
  { status: st || (msg ? 403 : 200), headers: { "content-type": "text/html; charset=utf-8", "cache-control": "no-store", "x-robots-tag": "noindex" } });
async function addrOf(req) { /* the address a request came from, kept only as part of its hash (never the address itself) */
  const ip = (req.headers.get("cf-connecting-ip") || "").slice(0, 64); const h = new Uint8Array(await crypto.subtle.digest("SHA-256", new TextEncoder().encode("ox-logs|" + ip)));
  return [...h.slice(0, 8)].map((x) => x.toString(16).padStart(2, "0")).join(""); }
async function logs(req, env, p) {
  const store = env.LOGS ? env.LOGS.get(env.LOGS.idFromName("logs")) : null; if (!store) return err(503, "no log store");
  const call = async (path, data) => (await store.fetch("https://logs" + path, { method: "POST", body: JSON.stringify(data) })).json();
  if (p === "/logs" && req.method === "POST") { /* a TV sends (its viewer pressed the button): the code back */
    const dev = req.headers.get("x-ox-device") || ""; if (!/^[0-9a-f]{32}$/.test(dev)) return err(400, "no TV id");
    const n = +(req.headers.get("content-length") || 0); if (n > LOG_MAX) return err(413, "too big");
    const t = await req.text(); if (!t.length) return err(400, "empty"); if (t.length > LOG_MAX) return err(413, "too big");
    const o = await call("/put", { dev, text: logScrub(t) }); if (!o.ok) return err(o.code || 500, o.message || "not kept");
    console.log("proxy: a log kept (" + Math.round(t.length / 1024) + " KB) as " + o.code.slice(0, 2) + "....");
    return json(200, { ok: true, code: o.code, days: LOG_DAYS });
  }
  if (p === "/logs" && req.method === "GET") return LOG_PAGE("");
  if (p === "/logs/read" && req.method === "POST") { /* the owner's page: the code and the password */
    let code = "", pw = ""; try { const f = await req.formData(); code = String(f.get("code") || "").trim().toUpperCase(); pw = String(f.get("password") || ""); } catch (e) {}
    const who = await addrOf(req);
    if (!(await call("/gate", { who })).ok) { console.log("proxy: the logs page closed for now: too many wrong passwords"); return LOG_PAGE("انكتبت كلمة سر غلط مرات كثيرة. الصفحة مقفلة لين تخلص هالساعة.", 429); }
    if (!env.LOGS_PASSWORD || !sameText(pw, env.LOGS_PASSWORD)) { await call("/fail", { who }); console.log("proxy: a log asked with a wrong password"); return LOG_PAGE("كلمة السر غلط."); }
    const o = /^[A-Z0-9]{6}$/.test(code) ? await call("/get", { code }) : { ok: false };
    if (!o.ok) return LOG_PAGE("ما فيه سجل بهالرمز (أو انمسح بعد ٧ أيام).");
    return new Response(o.text, { headers: { "content-type": "text/plain; charset=utf-8", "content-disposition": `attachment; filename="ouswisflix-log-${code}.txt"`, "cache-control": "no-store" } });
  }
  return err(404, "not found");
}
export class Logs { /* the logs: "l|CODE|i" its parts (a value holds 128 KB at most), "m|CODE" when and how many parts, "n|day|TV" a TV's count that day, "w|hour|who" the wrong passwords that hour ("w|hour|*": all of them) */
  constructor(state, env) { this.s = state.storage; this.env = env; }
  async fetch(req) {
    const u = new URL(req.url); let q = {}; try { q = await req.json(); } catch (e) {}
    const out = (o) => new Response(JSON.stringify(o), { headers: { "content-type": "application/json" } });
    const now = Date.now(), day = new Date(now).toISOString().slice(0, 10);
    if (u.pathname === "/put") {
      await this.sweep(now);
      const nk = "n|" + day + "|" + q.dev, n = (await this.s.get(nk)) || 0; if (n >= LOG_DAILY) return out({ ok: false, code: 429, message: "this TV sent its logs " + LOG_DAILY + " times today" });
      let code = ""; for (let i = 0; i < 8 && !code; i++) { const c = logCode(); if (!(await this.s.get("m|" + c))) code = c; } if (!code) return out({ ok: false, code: 500 });
      const t = String(q.text || ""), parts = []; for (let i = 0; i < t.length; i += 60000) parts.push(t.slice(i, i + 60000)); /* (60 000 letters: under 128 KB even in Arabic) */
      const put = { ["m|" + code]: { at: now, parts: parts.length }, [nk]: n + 1 }; parts.forEach((x, i) => { put["l|" + code + "|" + i] = x; });
      await this.s.put(put); return out({ ok: true, code });
    }
    const hr = Math.floor(now / 36e5), wk = (w) => "w|" + hr + "|" + w;
    if (u.pathname === "/gate") return out({ ok: ((await this.s.get(wk(q.who))) || 0) < PW_IP && ((await this.s.get(wk("*"))) || 0) < PW_ALL });
    if (u.pathname === "/fail") { await this.sweep(now); const a = ((await this.s.get(wk(q.who))) || 0) + 1, b = ((await this.s.get(wk("*"))) || 0) + 1; await this.s.put({ [wk(q.who)]: a, [wk("*")]: b }); return out({ ok: true }); }
    if (u.pathname === "/get") {
      const m = await this.s.get("m|" + q.code); if (!m || now - m.at > LOG_DAYS * 864e5) return out({ ok: false });
      let t = ""; for (let i = 0; i < m.parts; i++) t += (await this.s.get("l|" + q.code + "|" + i)) || ""; return out({ ok: true, text: t });
    }
    return out({ ok: false, code: 404 });
  }
  async sweep(now) { /* the ones past 7 days, and the counts of days gone */
    const all = await this.s.list(), day = new Date(now).toISOString().slice(0, 10), gone = [];
    for (const [k, v] of all) { if (k.startsWith("m|") && now - v.at > LOG_DAYS * 864e5) { const c = k.slice(2); gone.push(k); for (let i = 0; i < v.parts; i++) gone.push("l|" + c + "|" + i); } else if (k.startsWith("n|") && !k.startsWith("n|" + day + "|")) gone.push(k); else if (k.startsWith("w|") && !k.startsWith("w|" + Math.floor(now / 36e5) + "|")) gone.push(k); }
    for (let i = 0; i < gone.length; i += 128) await this.s.delete(gone.slice(i, i + 128));
  }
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
  if (p === "/logs" || p === "/logs/read") return logs(req, env, p);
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
  env = Object.assign(Object.create(env), { OX_DEV: dev }); // (this request's TV, for its share of each service)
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
      const all = await this.s.list(), gone60 = new Date(Date.parse(day) - 60 * 864e5).toISOString().slice(0, 10);
      const old = [...all.entries()].filter(([k, v]) => k !== "day" && !k.startsWith("b|") && !k.startsWith(day + "|") && !(k.startsWith("f|") && v && v.l >= gone60)).map(([k]) => k); // (a TV unseen 60 days: forgotten)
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
      const put = { [k("d", dev)]: dn + 1, [k("t", "all")]: tot + 1 }, f = await this.s.get("f|" + dev);
      if (!f) put["f|" + dev] = { f: day, l: day }; else if (f.l !== day) put["f|" + dev] = { f: f.f, l: day }; // (when the TV was first and last seen)
      await this.s.put(put);
      return out({ ok: true });
    }
    if (u.pathname === "/use") {
      const svc = String(q.svc || ""); const cap = num(env[svc.toUpperCase() + "_DAILY"], DEFAULTS[svc.toUpperCase() + "_DAILY"] || 0);
      const n = await get(k("s", svc)); if (n >= cap) return out({ ok: false });
      const dev = String(q.dev || ""), put = { [k("s", svc)]: n + 1 };
      if (dev) { const f = await this.s.get("f|" + dev); if (!f || f.f >= day) { /* (OUSWISFLIX: a TV first seen today: the new TVs' part of the day, together) */
        const nk = k("sn", svc), nn = await get(nk); if (nn >= Math.max(1, Math.ceil(cap * num(env.NEW_TVS_PCT, DEFAULTS.NEW_TVS_PCT) / 100))) return out({ ok: false, why: "new TVs' part" }); put[nk] = nn + 1; } }
      await this.s.put(put); return out({ ok: true });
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
