#!/usr/bin/env python3
"""Check that the configured public Faaze lease endpoint is reachable.

Uses a deliberately nonexistent, syntactically valid key. It never submits a
customer key and expects Faaze to reject the dummy key as unknown_key.
"""
import json
import urllib.error
import urllib.request

STORE_SLUG = "jonatan-saldanha-de-lacerda-cardoso"
PRODUCT_CODE = "mixauraat"
ENDPOINT = f"https://faaze.com/l/{STORE_SLUG}/v1/activate"
DUMMY_KEY = "ZYN-Q7KM-4P9D-8R2W-6X3A"
DEVICE = "0123456789abcdef0123456789abcdef"

body = json.dumps({
    "key": DUMMY_KEY,
    "product": PRODUCT_CODE,
    "device": DEVICE,
}).encode("utf-8")
request = urllib.request.Request(
    ENDPOINT,
    data=body,
    headers={"Content-Type": "application/json", "Accept": "application/json"},
    method="POST",
)
try:
    with urllib.request.urlopen(request, timeout=20) as response:
        status = response.status
        payload = json.loads(response.read().decode("utf-8"))
except urllib.error.HTTPError as error:
    status = error.code
    try:
        payload = json.loads(error.read().decode("utf-8"))
    except Exception as parse_error:
        raise SystemExit(f"Faaze returned HTTP {status} with a non-JSON error body") from parse_error
except Exception as error:
    raise SystemExit(f"Faaze endpoint is unreachable: {error}") from error

api_error = payload.get("error")
code = api_error.get("code") if isinstance(api_error, dict) else api_error
if status != 404 or code != "unknown_key":
    raise SystemExit(
        f"Unexpected Faaze response: HTTP {status}, error={code!r}. "
        "Expected HTTP 404 unknown_key for the dummy key."
    )

print("[PASS] Faaze signed-lease endpoint is reachable and rejects an unknown key.")
print("[INFO] This smoke test does not validate the owner's signing public key or a buyer's real license.")
