// the app's own server (tools/ouswisflix/proxy/src/worker.js), driven with made-up services (no network, no real key):
// node tests/proxy/test.mjs
import worker, { Limits, Logs, forgetRests, shortFor, ALT_MAX, geminiBodyFor } from "../../tools/ouswisflix/proxy/src/worker.js";

let fails = 0;
const check = (c, what) => { if (c) console.log("ok: " + what); else { console.log("FAIL: " + what); fails++; } };
const KEYS = { GEMINI_API_KEY: "gem-test-key-0123456789", GROQ_API_KEY: "groq-test-key-0123456789", OPENROUTER_API_KEY: "or-test-key-0123456789",
  SUBDL_API_KEY: "subdl-test-key-0123", SUBSOURCE_API_KEY: "subsrc-test-key-0123", ADMIN_TOKEN: "admin-test-token-0123456789abcdef" };

function fresh(extra) {
  forgetRests();
  const store = new Map();
  const storage = { async get(k) { return store.get(k); }, async put(k, v) { if (typeof k === "object") for (const [a, b] of Object.entries(k)) store.set(a, b); else store.set(k, v); },
    async delete(k) { for (const x of Array.isArray(k) ? k : [k]) store.delete(x); }, async list() { return new Map([...store]); } };
  const env = { ...KEYS, ...(extra || {}) }; const lim = new Limits({ storage }, env);
  env.LIMITS = { idFromName: () => "all", get: () => ({ fetch: (u, i) => lim.fetch(new Request(u, i)), __lim: lim }) }; env.__oxStore = store;
  return env;
}
// the services, made up: each call kept; FAIL says who fails and how
let calls = [], FAIL = {}, HANG = "";
globalThis.fetch = async (url, init) => {
  url = String(url); const h = new Headers(init && init.headers); calls.push({ url, h, body: init && init.body });
  const who = url.includes("generativelanguage") ? "gemini" : url.includes("groq") ? "groq" : url.includes("openrouter") ? "openrouter" : url.includes("subdl") ? "subdl" : url.includes("subsource") ? "subsource" : "?";
  if (HANG && url.includes(HANG)) return new Promise((ok, no) => { const s = init && init.signal; if (s) s.addEventListener("abort", () => no(new Error("aborted"))); }); // (a model Google keeps busy: no answer until the server gives up on it)
  if (FAIL[who]) return new Response(JSON.stringify({ error: { message: FAIL[who].msg || "Rate limit" } }), { status: FAIL[who].st });
  if (who === "gemini") return Response.json({ candidates: [{ content: { parts: [{ text: "جواب جيميناي" }] } }] });
  if (who === "groq" || who === "openrouter") return Response.json({ choices: [{ message: { content: "<think>x</think>```json\n[\"" + who + "\"]\n```" } }] });
  if (who === "subdl") return Response.json({ status: true, subtitles: [{ language: "AR", url: "/subtitle/1.zip?api_key=" + KEYS.SUBDL_API_KEY }] });
  if (who === "subsource") return url.endsWith("/download") ? new Response(new Uint8Array([80, 75, 3, 4, 1, 2]), { headers: { "content-type": "application/zip" } }) : Response.json({ data: [{ movieId: 7 }] });
  return new Response("?", { status: 500 });
};
const DEV = "0123456789abcdef0123456789abcdef";
const gbody = JSON.stringify({ contents: [{ parts: [{ text: "You translate film, TV and anime subtitles\n\n[\"a\"]" }] }], generationConfig: { temperature: 0.2, responseMimeType: "application/json" } });
async function ask(env, path, o = {}) {
  const r = await worker.fetch(new Request("https://x" + path, { method: o.method || (o.body ? "POST" : "GET"), body: o.body, headers: { ...(o.dev === null ? {} : { "x-ox-device": o.dev || DEV }), ...(o.h || {}) } }), env, {});
  const buf = new Uint8Array(await r.arrayBuffer()); const text = new TextDecoder().decode(buf); let j = null; try { j = JSON.parse(text); } catch (e) {}
  for (const v of Object.values(KEYS)) if (text.includes(v)) { console.log("FAIL: a key in the answer to " + path); fails++; }
  return { st: r.status, j, text, buf };
}

let env = fresh();
// only what the app asks
check((await ask(env, "/gemini/v1beta/models/gemini-2.5-flash:generateContent", { body: gbody, dev: null })).st === 400, "no TV id: turned down");
check((await ask(env, "/gemini/v1beta/models/gemini-9-ultra:generateContent", { body: gbody })).st === 404, "a model the app doesn't use: turned down");
check((await ask(env, "/gemini/v1beta/models/gemini-2.5-flash:generateContent", { body: JSON.stringify({ contents: [{ parts: [{ text: "x" }] }], tools: [{ googleSearch: {} }] }) })).st === 400, "a request with more than the app sends: turned down");
check((await ask(env, "/v1beta/models")).st === 404 && (await ask(env, "/subdl/api/v1/other")).st === 404, "another address: turned down");
check((await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie&api_key=x")).st === 400, "SubDL with a parameter of its own: turned down");
check((await ask(env, "/groq/openai/v1/chat/completions", { body: JSON.stringify({ model: "llama-4-paid", messages: [{ role: "user", content: "x" }] }) })).st === 400, "Groq with a model the app doesn't use: turned down");
check((await ask(env, "/gemini/v1beta/models/gemini-2.5-flash:generateContent", { body: "x".repeat(130 * 1024) })).st === 413, "a request too long: turned down");
check(calls.length === 0, "nothing turned down reached a service");
// the chain
calls = []; let r = await ask(env, "/gemini/v1beta/models/gemini-2.5-flash-lite:generateContent", { body: gbody });
check(r.st === 200 && r.j.candidates[0].content.parts[0].text === "جواب جيميناي" && calls.length === 1 && calls[0].h.get("x-goog-api-key") === KEYS.GEMINI_API_KEY, "Gemini answers, with the server's key");
FAIL = { gemini: { st: 429 } }; calls = []; r = await ask(env, "/gemini/v1beta/models/gemini-2.5-flash-lite:generateContent", { body: gbody });
{ const gc = calls.filter((c) => c.url.includes("generativelanguage")), gq = calls.find((c) => c.url.includes("groq"));
  check(gc.length === 3 && new Set(gc.map((c) => c.url)).size === 3 && gc[0].url.includes("gemini-2.5-flash-lite") && calls.indexOf(gq) === 3, "Gemini 429: every Gemini model asked first (each its own allowance), the one asked for at the head, then Groq");
  check(r.st === 200 && r.j.oxBy === "groq openai/gpt-oss-120b" && /^Gemini .* 429$/.test(r.j.oxAfter) && r.j.candidates[0].content.parts[0].text === "[\"groq\"]", "every Gemini model 429: Groq answers, in Gemini's shape, no thinking, no fences");
  check(gq && gq.h.get("authorization") === "Bearer " + KEYS.GROQ_API_KEY && JSON.parse(gq.body).messages[0].content.includes("Reply with valid JSON only"), "Groq asked with its key and the same question"); }
FAIL = { gemini: { st: 429 }, groq: { st: 429 } }; r = await ask(env, "/gemini/v1beta/models/gemini-2.5-flash-lite:generateContent", { body: gbody });
check(r.st === 200 && /^openrouter .*(:free|openrouter\/free)$/.test(r.j.oxBy), "Gemini and Groq failing: OpenRouter answers, a free model (" + (r.j && r.j.oxBy) + ")");
FAIL = { gemini: { st: 429, msg: "Quota exceeded PerDay" }, groq: { st: 500 }, openrouter: { st: 500 } }; env = fresh(); r = await ask(env, "/gemini/v1beta/models/gemini-2.5-flash-lite:generateContent", { body: gbody });
check(r.st === 429 && r.text.includes("PerDay"), "every one failing: Gemini's own failure back (the TV rests its model)");
FAIL = { gemini: { st: 404 } }; env = fresh(); calls = []; r = await ask(env, "/gemini/v1beta/models/gemini-2.0-flash:generateContent", { body: gbody });
check(r.st === 404 && calls.length === 1, "a Gemini model gone: back to the TV as it is (it asks its next)");
FAIL = {};
// OUSWISFLIX 1.5.7: the Story World's bonds as the TV asks them (2.5 with thinking): the model asked for busy, another
// Gemini model answers before any other service, the thinking left out for 2.0; an answer with no words counts as none
{ env = fresh(); const sb = JSON.stringify({ contents: [{ parts: [{ text: "bonds" }] }], generationConfig: { responseMimeType: "application/json", thinkingConfig: { thinkingBudget: 1024 } } });
  let n = 0; const real = globalThis.fetch; globalThis.fetch = async (url, init) => { url = String(url); if (url.includes("generativelanguage")) { calls.push({ url, body: init.body }); n++;
      if (url.includes("gemini-2.5-flash:")) return new Response(JSON.stringify({ error: { message: "Resource exhausted" } }), { status: 429 });
      if (url.includes("gemini-2.5-flash-lite:")) return Response.json({ candidates: [{ content: { parts: [{ text: "x", thought: true }] }, finishReason: "MAX_TOKENS" }] });
      return Response.json({ candidates: [{ content: { parts: [{ text: "{\"links\":[]}" }] } }] }); } return real(url, init); };
  calls = []; r = await ask(env, "/gemini/v1beta/models/gemini-2.5-flash:generateContent", { body: sb }); globalThis.fetch = real;
  const gl = calls.find((c) => c.url.includes("gemini-flash-latest:"));
  check(r.st === 200 && r.j.oxBy === "gemini gemini-flash-latest" && calls.length === 3 && !calls.some((c) => c.url.includes("groq")), "the model asked for busy, the next one with no words: another Gemini model answers, no other service asked");
  check(gl && JSON.parse(gl.body).generationConfig.thinkingConfig.thinkingBudget === 1024 && JSON.parse(calls[0].body).generationConfig.thinkingConfig.thinkingBudget === 1024, "the thinking setting kept for the 2.5 and latest models");
  check(!JSON.parse(geminiBodyFor(JSON.parse(sb), "gemini-2.0-flash")).generationConfig.thinkingConfig, "a 2.0 model asked by an older TV: the thinking setting still left out"); }
// the subtitles
env = fresh(); calls = []; r = await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie&languages=AR,EN&subs_per_page=30");
check(r.st === 200 && r.j.subtitles[0].url === "/subtitle/1.zip?api_key=" && calls[0].url.includes("api_key=" + KEYS.SUBDL_API_KEY), "SubDL: the key added here, taken out of the answer");
r = await ask(env, "/subsource/api/v1/movies/search?searchType=imdb&imdb=tt0903747&season=1");
check(r.st === 200 && calls[1].h.get("x-api-key") === KEYS.SUBSOURCE_API_KEY && r.j.data[0].movieId === 7, "Subsource's search with the server's key");
r = await ask(env, "/subsource/api/v1/subtitles/9001/download");
check(r.st === 200 && r.buf[0] === 80 && r.buf[1] === 75, "Subsource's file passed on as it comes");
// a work with no IMDb number: SubDL by its name and year (or its TMDB number), Subsource by its name
calls = []; r = await ask(env, "/subdl/api/v1/subtitles?film_name=" + encodeURIComponent("دراما تجريبية Mock") + "&year=2023&type=tv&season_number=1&episode_number=2&languages=AR,EN&subs_per_page=30");
check(r.st === 200 && calls[0] && calls[0].url.includes("film_name=") && calls[0].url.includes("year=2023"), "SubDL by name and year");
check((await ask(env, "/subdl/api/v1/subtitles?tmdb_id=12345&type=tv")).st === 200, "SubDL by the TMDB number");
check((await ask(env, "/subdl/api/v1/subtitles?film_name=x&year=99999&type=movie")).st === 400 && (await ask(env, "/subdl/api/v1/subtitles?year=2023&type=movie")).st === 400, "SubDL by name: a year that isn't one, or no name: turned down");
check((await ask(env, "/subsource/api/v1/movies/search?searchType=text&q=Mock%20Drama&season=1")).st === 200, "Subsource by name");
check((await ask(env, "/subsource/api/v1/movies/search?searchType=text&imdb=tt0133093")).st === 400 && (await ask(env, "/subsource/api/v1/movies/search?searchType=imdb&q=x")).st === 400, "Subsource: a search not as the app asks it: turned down");
// the limits
env = fresh({ DEVICE_DAILY: "3" }); for (let i = 0; i < 3; i++) await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie");
r = await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie"); check(r.st === 429 && r.text.includes("PerDay"), "a TV's day spent: 429 (the TV rests an hour)");
r = await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie", { dev: "f".repeat(32) }); check(r.st === 200, "another TV is not stopped by it");
env = fresh({ GEMINI_DAILY: "1" }); calls = []; await ask(env, "/gemini/v1beta/models/gemini-2.5-flash-lite:generateContent", { body: gbody }); r = await ask(env, "/gemini/v1beta/models/gemini-2.5-flash-lite:generateContent", { body: gbody });
check(r.st === 200 && r.j.oxBy.startsWith("groq") && r.j.oxAfter === "Gemini's day spent" && calls.filter((c) => c.url.includes("generativelanguage")).length === 1, "Gemini's day spent for the whole app: Groq takes it, Gemini not asked");
// one internet address for many TVs (a phone network): no limit by address, each TV its own day
env = fresh(); let ok = 0; for (let i = 0; i < 700; i++) { const d = i.toString(16).padStart(32, "0"); if ((await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie", { dev: d, h: { "cf-connecting-ip": "1.2.3.4" } })).st === 200) ok++; }
check(ok === 700, "700 requests from many TVs on one address: none turned down (" + ok + ")");
env = fresh(); ok = 0; for (let i = 0; i < 801; i++) if ((await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie")).st === 200) ok++;
check(ok === 800, "one TV's day: 800 requests, the next turned down (" + ok + ")");
// OUSWISFLIX: made-up TV ids: the TVs first seen today take together at most NEW_TVS_PCT (30) of a service's day; a TV
// seen on an earlier day still gets it; tomorrow today's new TVs are known; a TV unseen 60 days is forgotten
{ env = fresh({ SUBDL_DAILY: "10" }); const L = env.LIMITS.get(); const raw = async (path, data) => (await L.fetch("https://limits" + path, { method: "POST", body: JSON.stringify(data) })).json();
  const day = new Date().toISOString().slice(0, 10), before = new Date(Date.now() - 3 * 864e5).toISOString().slice(0, 10);
  const KNOWN = "a".repeat(32); await raw("/take", { dev: KNOWN }); // (a TV, then made one of earlier days by its record)
  let got = []; for (let i = 0; i < 5; i++) got.push((await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie", { dev: (i + 1).toString(16).padStart(32, "b") })).st);
  check(got.join(",") === "200,200,200,429,429", "5 TVs first seen today: 3 of SubDL's 10 for them together, the rest turned down (" + got.join(",") + ")");
  check((await raw("/use", { svc: "subdl", dev: KNOWN })).ok === false, "a TV first seen today too: the new TVs' part spent for it");
  env.__oxStore.set("f|" + KNOWN, { f: before, l: before });
  got = []; for (let i = 0; i < 8; i++) got.push((await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie", { dev: KNOWN })).st);
  check(got.join(",") === "200,200,200,200,200,200,200,429", "a TV seen on an earlier day: the rest of the day (7 of 10), not the new TVs' part (" + got.join(",") + ")");
  check(env.__oxStore.get("f|" + KNOWN).l === day && env.__oxStore.get("f|" + KNOWN).f === before, "its first day kept, its last day today");
  const NEWT = "1".padStart(32, "b"); env.__oxStore.set("f|" + NEWT, { f: before, l: before });
  const gone = new Date(Date.now() - 61 * 864e5).toISOString().slice(0, 10), OLD = "c".repeat(32); env.__oxStore.set("f|" + OLD, { f: gone, l: gone });
  env.__oxStore.set("day", before); L.__lim.day = null; await raw("/stats", {});
  check(!env.__oxStore.has("f|" + OLD) && env.__oxStore.has("f|" + KNOWN) && env.__oxStore.has("f|" + NEWT), "a new day: a TV unseen 60 days forgotten, the others kept");
  check((await raw("/use", { svc: "subsource", dev: NEWT })).ok === true && !env.__oxStore.has(day + "|sn|subsource"), "yesterday's new TV, today: known, the day open to it"); }
// the owner's page
env = fresh(); await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie");
check((await ask(env, "/admin/stats", { dev: null })).st === 404 && (await ask(env, "/admin/stats", { h: { authorization: "Bearer wrong-token-of-the-same-length-x" } })).st === 404, "the owner's page: no way in without its token");
const A = { authorization: "Bearer " + KEYS.ADMIN_TOKEN };
r = await ask(env, "/admin/stats", { h: A, dev: null }); check(r.st === 200 && r.j.requests === 1 && r.j.devices === 1 && r.j.services.subdl === 1 && r.j.top[0].device === DEV && r.j.limits.DEVICE_DAILY === 800 && !("IP_DAILY" in r.j.limits), "the day's counts: requests, TVs, each service");
r = await ask(env, "/admin/block?device=" + DEV, { method: "POST", h: A, dev: null }); check(r.st === 200, "a TV stopped");
r = await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie"); check(r.st === 403, "the stopped TV is turned down");
r = await ask(env, "/admin/stats", { h: A, dev: null }); check(r.j.blocked.includes(DEV), "the stopped TVs listed");
await ask(env, "/admin/unblock?device=" + DEV, { method: "POST", h: A, dev: null }); r = await ask(env, "/subdl/api/v1/subtitles?imdb_id=tt0133093&type=movie"); check(r.st === 200, "the TV back on");
r = await ask(env, "/health", { dev: null }); check(r.st === 200 && r.j.keys.gemini === true && r.j.keys.subsource === true && !r.text.includes("test-key"), "health: which keys, never a value");
// OUSWISFLIX: Send to the developer: a TV's log kept under a 6-letter code (keys, e-mails, addresses out), read back
// only on the owner's page with the code and LOGS_PASSWORD, five a day from one TV, gone after 7 days
{ const lstore = new Map(); const lst = { async get(k) { return lstore.get(k); }, async put(k, v) { if (typeof k === "object") for (const [a, b] of Object.entries(k)) lstore.set(a, b); else lstore.set(k, v); },
    async delete(k) { for (const x of Array.isArray(k) ? k : [k]) lstore.delete(x); }, async list() { return new Map([...lstore]); } };
  const lenv = fresh({ LOGS_PASSWORD: "owner-test-password" }); const lg = new Logs({ storage: lst }, lenv); lenv.LOGS = { idFromName: () => "logs", get: () => ({ fetch: (u, i) => lg.fetch(new Request(u, i)) }) };
  const big = "reason slow\n" + "[home] a line\n".repeat(9000) + "mail me@example.com key AIzaSyA1234567890abcdefghijklmnop at 192.168.1.20\n";
  let r = await ask(lenv, "/logs", { body: big, dev: null }); check(r.st === 400, "a log with no TV id: turned down");
  r = await ask(lenv, "/logs", { body: big }); const code = r.j && r.j.code; check(r.st === 200 && /^[A-HJKMNP-Z2-9]{6}$/.test(code || ""), "a log kept: a 6-letter code back (" + code + ")");
  const parts = [...lstore.keys()].filter((k) => k.startsWith("l|" + code + "|")).length; check(parts >= 2, "a long log kept in parts (" + parts + ")");
  r = await ask(lenv, "/logs", { dev: null }); check(r.st === 200 && r.text.includes("نزّل السجل") && r.text.includes("dir=\"rtl\""), "the owner's page, in Arabic");
  const form = (c, pw) => ({ method: "POST", body: new URLSearchParams({ code: c, password: pw }).toString(), h: { "content-type": "application/x-www-form-urlencoded" }, dev: null });
  r = await ask(lenv, "/logs/read", form(code, "wrong")); check(r.st === 403 && !r.text.includes("[home] a line"), "a wrong password: nothing of the log");
  r = await ask(lenv, "/logs/read", form(code.toLowerCase(), "owner-test-password")); check(r.st === 200 && r.text.startsWith("reason slow") && r.text.length > 100000, "the right code and password: the log, whole (" + r.text.length + " letters)");
  check(!r.text.includes("me@example.com") && !r.text.includes("AIzaSy") && !r.text.includes("192.168.1.20") && r.text.includes("[e-mail]"), "its e-mail, key and address taken out");
  r = await ask(lenv, "/logs/read", form("ZZZZZZ", "owner-test-password")); check(r.st === 403 && r.text.includes("ما فيه سجل"), "a code that isn't there: said so");
  for (let i = 0; i < 4; i++) await ask(lenv, "/logs", { body: "x" }); r = await ask(lenv, "/logs", { body: "x" }); check(r.st === 429, "a sixth log from one TV the same day: turned down");
  r = await ask(lenv, "/logs", { body: "y", dev: "fedcba9876543210fedcba9876543210" }); check(r.st === 200, "another TV the same day: kept");
  const m = lstore.get("m|" + code); m.at -= 8 * 864e5; lstore.set("m|" + code, m);
  r = await ask(lenv, "/logs/read", form(code, "owner-test-password")); check(r.st === 403, "after 7 days: gone");
  await ask(lenv, "/logs", { body: "z", dev: "00112233445566778899aabbccddeeff" }); check(![...lstore.keys()].some((k) => k.startsWith("l|" + code + "|") || k === "m|" + code), "after 7 days: its parts swept away");
  const noPw = fresh(); noPw.LOGS = lenv.LOGS; r = await ask(noPw, "/logs/read", form(code, "")); check(r.st === 403, "no password set on the server: nothing read");
  // OUSWISFLIX: wrong passwords: 5 an hour from one address close the page to it (the right one too), others still read;
  // 20 an hour from all close it to everyone; the next hour it opens again. No address kept as it is
  for (const k of [...lstore.keys()]) if (k.startsWith("w|")) lstore.delete(k);
  const r2 = await ask(lenv, "/logs", { body: "kept for the tries", dev: "abcdefabcdefabcdefabcdefabcdef12" }); const c2 = r2.j && r2.j.code;
  const from = (ip, pw) => { const f = form(c2, pw); f.h = { ...f.h, "cf-connecting-ip": ip }; return f; };
  for (let i = 0; i < 4; i++) await ask(lenv, "/logs/read", from("203.0.113.7", "wrong" + i));
  r = await ask(lenv, "/logs/read", from("203.0.113.7", "owner-test-password")); check(r.st === 200 && r.text === "kept for the tries", "4 wrong passwords from one address: the right one still reads");
  await ask(lenv, "/logs/read", from("203.0.113.7", "wrong4")); r = await ask(lenv, "/logs/read", from("203.0.113.7", "owner-test-password"));
  check(r.st === 429 && r.text.includes("مقفلة") && !r.text.includes("kept for the tries"), "5 wrong passwords from one address: closed to it, the right one too");
  r = await ask(lenv, "/logs/read", from("198.51.100.9", "owner-test-password")); check(r.st === 200, "another address: still reads");
  check(![...lstore.keys()].some((k) => k.includes("203.0.113.7")) && ![...lstore.values()].some((v) => typeof v === "string" && v.includes("203.0.113.7")), "no address kept as it is");
  for (let i = 0; i < 15; i++) await ask(lenv, "/logs/read", from("192.0.2." + (i % 4), "wrong"));
  r = await ask(lenv, "/logs/read", from("198.51.100.9", "owner-test-password")); check(r.st === 429, "20 wrong passwords an hour from all addresses: closed to everyone");
  for (const k of [...lstore.keys()]) if (k.startsWith("w|")) { const v = lstore.get(k); lstore.delete(k); const [, h, w] = k.split("|"); lstore.set("w|" + (+h - 1) + "|" + w, v); }
  r = await ask(lenv, "/logs/read", from("203.0.113.7", "owner-test-password")); check(r.st === 200, "the next hour: open again");
  await ask(lenv, "/logs/read", from("203.0.113.7", "wrong")); check(![...lstore.keys()].some((k) => k.startsWith("w|") && !k.startsWith("w|" + Math.floor(Date.now() / 36e5) + "|")), "the hour gone: its counts swept away"); }
// OUSWISFLIX: the Story World's names (the TV waits 25 s): a Gemini model that never answers is left after 10 s, the
// next one answers in time; the bonds (the TV waits 90 s) give a model 20 s
{ FAIL = {}; HANG = "gemini-2.5-flash:"; const nenv = fresh(); calls = [];
  const nb = JSON.stringify({ contents: [{ parts: [{ text: "Characters. For every one, reply with: i; name: the character's name\n\n[]" }] }], generationConfig: { responseMimeType: "application/json" } });
  const t0 = Date.now(); const r = await ask(nenv, "/gemini/v1beta/models/gemini-2.5-flash:generateContent", { body: nb }); const s = (Date.now() - t0) / 1000;
  check(r.st === 200 && r.j.oxBy === "gemini gemini-2.5-flash-lite" && s >= 9 && s < 15, "the names: a model that never answers left after 10 s, the next answers (" + s.toFixed(1) + " s, by " + (r.j && r.j.oxBy) + ")");
  const bb = JSON.stringify({ contents: [{ parts: [{ text: "Reply with two lists. first: x\n\n[]" }] }] }); forgetRests(); const t1 = Date.now();
  const r2 = await ask(nenv, "/gemini/v1beta/models/gemini-2.5-flash:generateContent", { body: bb }); const s2 = (Date.now() - t1) / 1000;
  check(r2.st === 200 && r2.j.oxBy === "gemini gemini-2.5-flash-lite" && s2 >= 19 && s2 < 25, "the bonds: a model that never answers left after 20 s, the next answers (" + s2.toFixed(1) + " s)"); HANG = ""; }
// OUSWISFLIX: the models their services answer 404 for (gone) not asked any more
{ FAIL = { gemini: { st: 503, msg: "This model is currently experiencing high demand." }, groq: { st: 413 }, openrouter: { st: 429 } }; const genv = fresh(); calls = [];
  await ask(genv, "/gemini/v1beta/models/gemini-2.5-flash:generateContent", { body: JSON.stringify({ contents: [{ parts: [{ text: "Reply with two lists. first: x\n\n[]" }] }] }) });
  check(!calls.some((c) => /gemini-2\.0-flash|llama-3\.3-70b-versatile|nemotron-3-ultra/.test(c.url + (c.body || ""))), "the gone models (gemini-2.0-flash, llama-3.3-70b-versatile, nemotron) not tried by the server itself"); FAIL = {};
  calls = []; const ga = await ask(genv, "/groq/openai/v1/chat/completions", { body: JSON.stringify({ model: "llama-3.3-70b-versatile", messages: [{ role: "user", content: "x" }] }) });
  check(ga.st === 200 && calls.length === 1 && JSON.parse(calls[0].body).model === "llama-3.3-70b-versatile", "a TV asking for one of them by name: passed on as before"); }
// OUSWISFLIX: a long request (the bonds with a Wikipedia article): cut down for the services after Gemini, the
// article's start, the question and the list of characters kept; a short one as it is
{ const art = "Plot. " + "The two families feud over the sea. ".repeat(800), list = "[{\"i\":0,\"character\":\"Adil Koçari\"},{\"i\":1,\"character\":\"Şerif Furtuna\"}]";
  const long = "You know films and TV series well. Reply with two lists. first: x.\n\nWikipedia:\n<<<\n" + art + "\n>>>\n\n" + list, s = shortFor(long);
  check(s.length <= ALT_MAX + 10 && s.startsWith("You know films and TV series well. Reply with two lists. first: x.") && s.includes("Wikipedia:\n<<<\nPlot. The two families feud") && s.endsWith(list) && s.includes("[…]\n>>>"), "a long request: the article cut to fit (" + s.length + " letters), the question and the list kept whole");
  check(shortFor("short\n<<<\nx\n>>>\n[]") === "short\n<<<\nx\n>>>\n[]", "a short request: as it is");
  // a long request that isn't the bonds (a translation): Gemini given its 40 s as before, the others sent it whole
  FAIL = {}; HANG = "gemini-2.5-flash-lite:"; const tenv = fresh(); FAIL = { gemini: { st: 503 } }; calls = []; const tlong = "You translate film, TV and anime subtitles\n\n<<<\n" + art + "\n>>>\n[\"a\"]"; const t4 = Date.now();
  const rt = await ask(tenv, "/gemini/v1beta/models/gemini-2.5-flash-lite:generateContent", { body: JSON.stringify({ contents: [{ parts: [{ text: tlong }] }] }) }); const s4 = (Date.now() - t4) / 1000;
  const tq = calls.find((c) => c.url.includes("groq")); HANG = ""; FAIL = {};
  check(rt.st === 200 && s4 >= 39 && tq && JSON.parse(tq.body).messages.slice(-1)[0].content === tlong, "a translation: each Gemini model still 40 s, the others sent it whole (" + s4.toFixed(1) + " s)");
  // the main model busy, the other Gemini models busy or not answering, Groq answers (with the short request)
  FAIL = {}; HANG = "generativelanguage"; const benv = fresh(); calls = []; const t2 = Date.now();
  const rb = await ask(benv, "/gemini/v1beta/models/gemini-2.5-flash:generateContent", { body: JSON.stringify({ contents: [{ parts: [{ text: long }] }], generationConfig: { responseMimeType: "application/json" } }) }); const s3 = (Date.now() - t2) / 1000;
  const gq = calls.find((c) => c.url.includes("groq")); const gqText = gq ? JSON.parse(gq.body).messages.slice(-1)[0].content : "";
  check(rb.st === 200 && /^groq /.test(rb.j.oxBy) && s3 < 75, "every Gemini model not answering: Groq answers within the server's 75 s (" + s3.toFixed(1) + " s, by " + (rb.j && rb.j.oxBy) + ")");
  check(gq && gqText.length < long.length && gqText.length <= ALT_MAX + 200 && gqText.includes(list), "Groq got the short request (" + gqText.length + " of " + long.length + " letters), the list of characters in it");
  HANG = "";
  // the main model busy (503), Groq refusing the size (413), OpenRouter answers
  FAIL = { gemini: { st: 503, msg: "This model is currently experiencing high demand." }, groq: { st: 413 } }; const oenv = fresh(); calls = [];
  const ro = await ask(oenv, "/gemini/v1beta/models/gemini-2.5-flash:generateContent", { body: JSON.stringify({ contents: [{ parts: [{ text: long }] }], generationConfig: { responseMimeType: "application/json" } }) });
  check(ro.st === 200 && /^openrouter /.test(ro.j.oxBy), "Gemini busy, Groq refusing: OpenRouter answers (" + (ro.j && ro.j.oxBy) + ")");
  // every one failing: Gemini's own busy answer back to the TV, within the server's 75 s
  FAIL = { gemini: { st: 503, msg: "This model is currently experiencing high demand." }, groq: { st: 413 }, openrouter: { st: 429 } }; const fenv = fresh(); calls = [];
  const rf = await ask(fenv, "/gemini/v1beta/models/gemini-2.5-flash:generateContent", { body: JSON.stringify({ contents: [{ parts: [{ text: long }] }] }) });
  check(rf.st === 503 && rf.text.includes("high demand"), "every one failing: Gemini's own busy answer back (the TV shows what it has)"); FAIL = {}; }
// OUSWISFLIX: the subtitles' translation (the TV waits 45 s): the whole answer within 40 s, each Gemini model 12 s at most,
// a refusal for the day's or the minute's allowance passed at once, a model that didn't answer not asked again at once,
// the request to the services after Gemini sent whole; the other requests' times as before
{ const subText = "You translate film, TV and anime subtitles into Arabic for Arabic viewers: natural, clear Modern Standard Arabic, as Arabic streaming services subtitle. Below is a JSON array of 2 subtitle lines. Reply with a JSON array of exactly 2 strings.\n\n[\"Say my name.\",\"You're Heisenberg.\"]";
  const subBody = JSON.stringify({ contents: [{ parts: [{ text: subText }] }], generationConfig: { temperature: 0.2, responseMimeType: "application/json", responseSchema: { type: "ARRAY", items: { type: "STRING" } } } });
  const subsAsk = async (e) => { const t0 = Date.now(); const r = await ask(e, "/gemini/v1beta/models/gemini-2.5-flash-lite:generateContent", { body: subBody }); return [r, (Date.now() - t0) / 1000]; };
  // 1. the model asked not answering: left after 12 s, the next Gemini model answers, sent the instructions whole
  FAIL = {}; HANG = "gemini-2.5-flash-lite:"; let e = fresh(); calls = []; let [r, s] = await subsAsk(e);
  const g2 = calls.find((c) => c.url.includes("generativelanguage") && !c.url.includes("gemini-2.5-flash-lite:"));
  check(r.st === 200 && r.j.oxBy && /^gemini /.test(r.j.oxBy) && s >= 11 && s < 25 && g2 && JSON.parse(g2.body).contents[0].parts[0].text === subText, "subtitles: a model that never answers left after 12 s, the next Gemini model answers, the instructions whole (" + s.toFixed(1) + " s, by " + (r.j && r.j.oxBy) + ")");
  // 5. asked again at once: the model that didn't answer not asked again, the answer at once
  calls = []; [r, s] = await subsAsk(e);
  check(r.st === 200 && s < 3 && !calls.some((c) => c.url.includes("gemini-2.5-flash-lite:")), "subtitles asked again at once: the model that didn't answer not asked again (" + s.toFixed(1) + " s, " + calls.length + " asked)");
  // 2. every Gemini model not answering: Groq answers within 40 s, sent the request whole
  HANG = "generativelanguage"; e = fresh(); calls = []; [r, s] = await subsAsk(e);
  const gq = calls.find((c) => c.url.includes("groq"));
  check(r.st === 200 && /^groq /.test(r.j.oxBy) && s >= 24 && s < 40 && gq && JSON.parse(gq.body).messages.slice(-1)[0].content.startsWith(subText + "\n\nReply with valid JSON only"), "subtitles, every Gemini model not answering: Groq answers within 40 s, the request whole (and the server's own JSON line after it, as before) (" + s.toFixed(1) + " s)");
  // 3. Gemini's allowance spent (429): its next model and then Groq asked at once, no waiting
  HANG = ""; FAIL = { gemini: { st: 429, msg: "Quota exceeded" } }; e = fresh(); calls = []; [r, s] = await subsAsk(e);
  check(r.st === 200 && /^groq /.test(r.j.oxBy) && s < 3 && calls.filter((c) => c.url.includes("generativelanguage")).length === 3, "subtitles, Gemini's allowance spent: the next one asked at once (" + s.toFixed(1) + " s)");
  // 4. every one not answering: the answer back to the TV within 40 s
  FAIL = {}; HANG = "api"; e = fresh(); calls = []; [r, s] = await subsAsk(e);
  check(r.st !== 200 && s <= 40.5, "subtitles, every one not answering: an answer back within 40 s (" + r.st + " in " + s.toFixed(1) + " s)");
  // 6. the descriptions' and the TV guide's translation: each Gemini model still 40 s (the names 10 s and the bonds 20 s above)
  for (const [lb, tx] of [["the descriptions", "Translate this text from a film and TV catalogue (a description or an episode title) into natural Modern Standard Arabic.\n\nx"], ["the TV guide", "You translate TV guide (EPG) programme titles and descriptions into natural Modern Standard Arabic.\n\n[\"x\"]"]]) {
    FAIL = {}; HANG = "gemini-2.5-flash-lite:"; e = fresh(); calls = []; const t0 = Date.now();
    const rr = await ask(e, "/gemini/v1beta/models/gemini-2.5-flash-lite:generateContent", { body: JSON.stringify({ contents: [{ parts: [{ text: tx }] }] }) }); const ss = (Date.now() - t0) / 1000;
    check(rr.st === 200 && /^gemini /.test(rr.j.oxBy) && ss >= 39 && ss < 45, lb + "' translation: each Gemini model still 40 s (" + ss.toFixed(1) + " s)"); }
  HANG = ""; FAIL = {}; }
console.log(fails ? `${fails} FAILED` : "all passed"); process.exit(fails ? 1 : 0);
