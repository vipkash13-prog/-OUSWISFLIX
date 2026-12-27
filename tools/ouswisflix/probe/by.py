# who answered, from the server's answer (no text of it printed): "gemini (the model asked)", the service named by the server, or the error's words
import json, sys
try: j = json.load(open(sys.argv[1]))
except Exception: print("?"); sys.exit()
if "candidates" in j: print(j.get("oxBy") or "gemini (the model asked)")
else: print("error: " + str((j.get("error") or {}).get("message", ""))[:120])
