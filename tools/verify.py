#!/usr/bin/env python3
"""AttoLang verification automation utility (optional helper; core compiler is C++20)."""
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ATTOC = ROOT / "build" / "attoc"
TESTS = ROOT / "build" / "atto_tests"

def main() -> int:
    if not ATTOC.exists():
        print("Error: build/attoc not found. Compile C++20 sources first.", file=sys.stderr)
        return 1
    ver = subprocess.check_output([str(ATTOC), "--version"], text=True).strip()
    print(f"Compiler: {ver}")
    test_proc = subprocess.run([str(TESTS), "--json"], capture_output=True, text=True)
    data = json.loads(test_proc.stdout)
    print(f"Unit Tests: {data['passed']}/{data['total']} passed ({data['durationMs']:.2f} ms)")
    for ex in ["hello.atto", "fibonacci.atto", "structs.atto", "control_flow.atto"]:
        path = ROOT / "examples" / ex
        res = subprocess.run([str(ATTOC), "run", str(path)], capture_output=True, text=True)
        print(f"Example {ex}: exit={res.returncode} ({len(res.stdout.splitlines())} lines)")
        if res.returncode != 0:
            print(res.stderr, file=sys.stderr)
            return 1
    return 0 if data["failed"] == 0 else 1

if __name__ == "__main__":
    raise SystemExit(main())
