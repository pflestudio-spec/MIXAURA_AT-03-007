#!/usr/bin/env python3
"""Check whether the configured public Faaze signed-lease route responds.

A dummy key is used; no customer key is ever sent. A 404 unknown_key confirms
that the store/product route accepted the request. A 403 still confirms that
the HTTPS endpoint answered, but is reported as a warning because CI egress
may be denied before license lookup. Neither outcome validates the signing
public key or a buyer's real license.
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
        response_body = response.read().decode("utf-8", errors="replace")
except urllib.error.HTTPError as error:
    status = error.code
    response_body = error.read().decode("utf-8", errors="replace")
except Exception as error:
    raise SystemExit(f"Faaze endpoint is unreachable: {error}") from error

try:
    payload = json.loads(response_body)
except json.JSONDecodeError:
    payload = None

api_error = payload.get("error") if isinstance(payload, dict) else None
code = api_error.get("code") if isinstance(api_error, dict) else api_error

if status == 404 and code == "unknown_key":
    print("[PASS] Faaze accepted the store/product route and rejected the dummy key as unknown_key.")
elif status == 403:
    detail = json.dumps(payload, ensure_ascii=False)[:500] if payload is not None else response_body[:500]
    print("[WARN] Faaze HTTPS endpoint responded, but returned HTTP 403 before this smoke test could verify the store/product route.")
    print(f"[WARN] Response detail: {detail}")
    print("[WARN] CI reachability is confirmed; real license activation and signing-key match remain unverified.")
else:
    detail = json.dumps(payload, ensure_ascii=False)[:500] if payload is not None else response_body[:500]
    raise SystemExit(
        f"Unexpected Faaze response: HTTP {status}, error={code!r}, body={detail!r}. "
        "Expected HTTP 404 unknown_key or an HTTP 403 access restriction."
    )

print("[INFO] This smoke test does not validate the owner's signing public key or a buyer's real license.")
