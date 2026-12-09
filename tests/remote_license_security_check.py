#!/usr/bin/env python3
"""Static guardrails for Faaze signed-lease licensing."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
source = ROOT / "Source"
checks = []


def check(label: str, ok: bool) -> None:
    checks.append((label, bool(ok)))
    print(f"[{'PASS' if ok else 'FAIL'}] {label}")


all_source = "\n".join(
    path.read_text(encoding="utf-8", errors="ignore")
    for path in source.rglob("*")
    if path.is_file() and path.suffix.lower() in {".h", ".hpp", ".cpp", ".c"}
)
client_h = (source / "Licensing/RemoteLicenseClient.h").read_text(encoding="utf-8")
client_cpp = (source / "Licensing/RemoteLicenseClient.cpp").read_text(encoding="utf-8")
lease_cpp = (source / "Licensing/FaazeLease.cpp").read_text(encoding="utf-8")
verifier_cpp = (source / "Licensing/Ed25519Verifier.cpp").read_text(encoding="utf-8")
activation = (source / "GUI/ActivationPanel.cpp").read_text(encoding="utf-8")
processor_h = (source / "PluginProcessor.h").read_text(encoding="utf-8")
processor_cpp = (source / "PluginProcessor.cpp").read_text(encoding="utf-8")

check(
    "Only Faaze's documented signed-lease endpoints are configured",
    all(
        endpoint in client_cpp
        for endpoint in ("/v1/activate", "/v1/refresh", "/v1/deactivate")
    )
    and "dj9qhhmm8u.zite.so" not in all_source,
)
check(
    "Lease request uses the documented product, device, key, and lease-id fields",
    all(field in client_cpp for field in ('{ "key",', '{ "product",', '{ "device",', '{ "lid",')),
)
check(
    "Store slug, product code, and signing public key are configured without a private key",
    all(value in lease_cpp for value in ("kProductCode", "kStoreSlug", "kSigningPublicKey"))
    and "PRIVATE KEY" not in all_source,
)
check(
    "Lease signatures are checked with Ed25519 before parsing entitlement fields",
    verifier_cpp.index("EVP_DigestVerify") < len(verifier_cpp)
    and lease_cpp.index("verifyEd25519") < lease_cpp.index('getProperty ("lid"'),
)
check(
    "Product, device binding, expiry, tier, and trial end are validated",
    all(
        field in lease_cpp
        for field in ('"product"', '"device"', '"exp"', '"tier"', '"trial_end"')
    ),
)
check(
    "Network requests run on a worker thread with HTTPS redirects disabled and a timeout",
    "juce::Thread" in client_h
    and "createInputStream (options)" in client_cpp
    and "withNumRedirectsToFollow (0)" in client_cpp
    and "withConnectionTimeoutMs" in client_cpp,
)
check(
    "Lease and buyer key persistence uses Windows DPAPI",
    "CryptProtectData" in client_cpp
    and "CryptUnprotectData" in client_cpp
    and "Crypt32" in (ROOT / "CMakeLists.txt").read_text(encoding="utf-8"),
)
check(
    "Activation accepts one individual signed-lease key without collecting buyer email",
    "emailField" not in activation and "license.activate (key)" in activation,
)
check(
    "Activation UI documents Faaze signed-lease key format and normalizes pasted keys",
    "ZYN-XXXX-XXXX-XXXX-XXXX" in activation
    and "toUpperCase()" in client_cpp
    and 'removeCharacters (" \\t\\r\\n")' in client_cpp,
)
check(
    "Audio callback consumes only the atomic authorization snapshot",
    "licenseActive.load (std::memory_order_acquire)" in processor_cpp
    and "std::atomic<bool> licenseActive" in processor_h
    and "createInputStream" not in processor_cpp
    and "validateLease" not in processor_cpp,
)
check(
    "No App Key, signing seed, private key, or administrative credential is embedded",
    "fz_pk_" not in all_source
    and not re.search(r"(?i)(?:signing[_-]?seed|private[_-]?key)\s*[:=]", all_source)
    and "-----BEGIN PRIVATE KEY-----" not in all_source,
)

failures = sum(1 for _, ok in checks if not ok)
print(f"\nFaaze licensing static checks: {len(checks) - failures}/{len(checks)} passed")
sys.exit(1 if failures else 0)
