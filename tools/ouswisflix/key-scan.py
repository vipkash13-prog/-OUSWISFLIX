#!/usr/bin/env python3
"""OUSWISFLIX: the keys of Gemini, Groq, OpenRouter, SubDL and Subsource live on the app's own server
(tools/ouswisflix/proxy), never in the app. This looks for each of them, from the repository's secrets, in every file
of every APK given (the native libraries, the Java code, the assets...): as it is, as the build used to scramble it
(tools/build.sh, before the server), in base64 and in hex. Fails when one is found. No key is ever printed: only its
name, and where it was found. Usage: key-scan.py <apk>..."""
import base64, binascii, hashlib, os, sys, zipfile

NAMES = ("GEMINI_API_KEY", "GROQ_API_KEY", "OPENROUTER_API_KEY", "SUBDL_API_KEY", "SUBSOURCE_API_KEY")
def forms(name, v):
    raw = v.encode(); pad = hashlib.sha256(b"sb:" + name.encode()).digest()
    return [raw, bytes(c ^ pad[i % 32] for i, c in enumerate(raw)), base64.b64encode(raw), binascii.hexlify(raw)]
apks = sys.argv[1:]; bad = 0; files = {}
for apk in apks:
    z = zipfile.ZipFile(apk); files[apk] = [(n, z.read(n)) for n in z.namelist()]
for name in NAMES:
    v = os.environ.get(name, "").strip().strip("\"'")
    if len(v) < 8: print("== %s: not checked (no secret in this run)" % name); continue
    fs = forms(name, v); found = [(a.rsplit("/", 1)[-1], n) for a in apks for n, b in files[a] if any(f in b for f in fs)]
    if found: bad = 1; print("== %s: WRONG: found in %s" % (name, ", ".join("%s:%s" % x for x in found[:6])))
    else: print("== %s: in none of the %d APKs (%d files looked at)" % (name, len(apks), sum(len(files[a]) for a in apks)))
sys.exit(bad)
