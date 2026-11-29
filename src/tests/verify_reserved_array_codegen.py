#!/usr/bin/env python3
"""Verify optimized reserved Array paths keep public push overhead cold."""

from __future__ import annotations

import argparse
import re
import subprocess
from pathlib import Path


def run(command: list[str], purpose: str) -> None:
    completed = subprocess.run(command, text=True, capture_output=True)
    if completed.returncode != 0:
        raise SystemExit(
            f"{purpose} failed ({completed.returncode})\n"
            f"stdout:\n{completed.stdout}\nstderr:\n{completed.stderr}"
        )


def definitions(ir: str) -> dict[str, str]:
    found: dict[str, str] = {}
    pattern = re.compile(r'^define[^\n]*@"([^"]+)"[^\n]*\{\n(.*?)^\}', re.M | re.S)
    for match in pattern.finditer(ir):
        found[match.group(1)] = match.group(2)
    return found


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--opt", required=True)
    parser.add_argument("--source", required=True)
    parser.add_argument("--std", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()

    output = Path(args.output)
    raw = output.with_suffix(".ll")
    optimized = output.with_name(output.name + "-o2.ll")
    run(
        [
            args.compiler,
            "--emit-llvm",
            args.source,
            "--lib",
            f"std={args.std}",
            "-o",
            str(raw),
        ],
        "reserved Array workload compilation",
    )
    run([args.opt, "-O2", str(raw), "-S", "-o", str(optimized)], "LLVM O2")

    functions = definitions(optimized.read_text(encoding="utf-8"))
    workloads = [
        body for name, body in functions.items() if name.endswith("$collections_workload")
    ]
    if len(workloads) != 1:
        raise SystemExit("could not identify the reserved collections workload")
    workload = workloads[0]
    if "storage.slot" not in workload:
        raise SystemExit("reserved scalar push no longer lowers to a direct hot-path store")
    if re.search(r'call[^\n]*::push"', workload):
        raise SystemExit("reserved scalar push regressed to an out-of-line public push")
    if len(re.findall(r'call[^\n]*::pushWithGrowth"', workload)) != 1:
        raise SystemExit("reserved scalar push must retain exactly one cold growth call")

    array_appends = [
        body
        for name, body in functions.items()
        if name.endswith("::append")
        and "$specialization" in name
        and "::reserve\"" in body
    ]
    if not array_appends:
        raise SystemExit("could not identify the specialized Array append implementation")
    for append in array_appends:
        if re.search(r'call[^\n]*::push"', append) or "storage.slot" not in append:
            raise SystemExit("bulk append regressed to repeated public push calls")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
