#!/usr/bin/env python3
"""Create targeted, deterministic remediation hints from CI logs.

This script never changes source files. It writes a report for maintainers and
GitHub Copilot to review, avoiding unreviewed automatic edits to DSP/licensing.
"""
from __future__ import annotations
import argparse
from pathlib import Path
import re

RULES = [
    (r"FetchContent|Could not resolve host|Failed to clone|repository .*not found|git.*exit code",
     "Dependency fetch failed (JUCE). Check runner network access, repository URL/tag availability, and FetchContent cache; rerun configure after dependency access is restored."),
    (r"CMake Error|Could NOT find|No CMAKE_CXX_COMPILER|generator",
     "CMake configuration failed. Check Visual Studio 2022 C++ workload, Windows SDK, CMake generator/architecture, and any missing find_package dependency."),
    (r"fatal error C1083|cannot open include file|No such file or directory",
     "A header/source dependency is missing. Verify include spelling/case, target include directories, JUCE module paths, and that the source is listed in target_sources()."),
    (r"error C[0-9]{4}|error: .*not declared|does not name a type|no member named",
     "C++ compilation failed. Start with the first compiler error (later errors may cascade); check declaration/definition consistency, namespaces, includes, and JUCE 8 API signatures."),
    (r"LNK[0-9]{4}|undefined reference|unresolved external symbol",
     "Linking failed. Check that the implementation file is part of the target, required JUCE modules are linked, and runtime/architecture settings match (x64, MSVC runtime)."),
    (r"Timeout|timed out|TIMEOUT|hang|stall|stalled",
     "A test timed out or stalled. Reproduce the named test alone, inspect loops and waits, confirm no blocking lock/network call in the audio callback, and profile the test before changing timeout values."),
    (r"AudioQuality|continuity|click|step|dropout|FAIL.*(level|step|peak)|\[FAIL\]",
     "Audio/DSP quality check failed. Inspect the test's sample rate and block size, impulse/continuity/click metrics, pitch error and transition boundaries. Fix the DSP path and add a regression case; do not loosen thresholds without evidence."),
    (r"Realtime|heap allocations|allocation|mutex|lock-free|race",
     "Real-time safety check failed. Trace the callback call graph for new/delete, containers that resize, mutexes, I/O, SDK calls or waits. Move preparation to prepareToPlay()/message thread and publish state through verified lock-free atomics."),
    (r"pluginval|strictness|validation failed|failed to load|could not load",
     "pluginval rejected the VST3. Review pluginval logs for the first failing test, then inspect bus layouts, parameter/state serialization, editor construction/destruction and plugin metadata."),
    (r"remote license|license|licence|HTTPS|activation",
     "License API or activation flow may be affected. Check the current MixAura API contract, owner-secret configuration, token/device validation, rate limits and email delivery. Never commit master secrets, buyer codes or tokens; keep network, persistence and cryptography outside the audio callback."),
]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--logs-dir", default="ci-logs")
    parser.add_argument("--output", default="AUTO_FIX_SUGGESTIONS.md")
    args = parser.parse_args()
    log_dir = Path(args.logs_dir)
    contents = []
    for path in sorted(log_dir.rglob("*")) if log_dir.exists() else []:
        if path.is_file() and path.suffix.lower() in {".log", ".txt", ".xml"}:
            try:
                contents.append((path.as_posix(), path.read_text(encoding="utf-8", errors="replace")))
            except OSError:
                continue
    combined = "\n".join(text for _, text in contents)
    found = []
    for pattern, advice in RULES:
        if re.search(pattern, combined, re.IGNORECASE):
            found.append(advice)
    out = [
        "# MIXAURA AT 2001 — CI remediation suggestions",
        "",
        "This is a deterministic triage report generated from workflow logs. It does not modify project source files. Review each suggestion and reproduce failures before applying changes.",
        "",
    ]
    if found:
        for i, item in enumerate(found, 1):
            out.append(f"{i}. {item}")
    else:
        out.append("No known failure signature was detected in the captured logs. Confirm the workflow's job status and inspect the full logs/artifacts for warnings.")
    out += ["", "## Captured logs", ""]
    if contents:
        out.extend(f"- `{name}`" for name, _ in contents)
    else:
        out.append("- No log files were captured.")
    Path(args.output).write_text("\n".join(out) + "\n", encoding="utf-8")
    print(Path(args.output).read_text(encoding="utf-8"))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
