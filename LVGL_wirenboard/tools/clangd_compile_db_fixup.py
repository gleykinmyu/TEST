#!/usr/bin/env python3
"""Make compile_commands.json usable by clangd on Windows (absolute xtensa GCC path)."""

from __future__ import annotations

import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DB_PATH = ROOT / "compile_commands.json"
COMPILER_RE = re.compile(r"^xtensa-esp32s3-elf-(g\+\+|gcc)(\s+|$)")


def toolchain_bin() -> Path:
    env = os.environ.get("CLANGD_XTENSA_TOOLCHAIN_BIN")
    if env:
        p = Path(env)
        if (p / "xtensa-esp32s3-elf-g++.exe").exists() or (p / "xtensa-esp32s3-elf-g++").exists():
            return p
    for cand in (
        Path("C:/.platformio/packages/toolchain-xtensa-esp-elf/bin"),
        Path.home() / ".platformio/packages/toolchain-xtensa-esp-elf/bin",
    ):
        if (cand / "xtensa-esp32s3-elf-g++.exe").exists():
            return cand
    print(
        "xtensa-esp32s3 toolchain not found; build env esp32s3_lcd7_cache64 once in PlatformIO.",
        file=sys.stderr,
    )
    sys.exit(1)


def main() -> None:
    if not DB_PATH.is_file():
        print(f"missing {DB_PATH}; run: python -m platformio run -t compiledb -e esp32s3_lcd7_cache64", file=sys.stderr)
        sys.exit(1)

    tc = toolchain_bin().as_posix()
    db = json.loads(DB_PATH.read_text(encoding="utf-8"))
    for entry in db:
        entry["command"] = COMPILER_RE.sub(
            lambda m: f"{tc}/xtensa-esp32s3-elf-{m.group(1)}{m.group(2)}",
            entry["command"],
        )
    DB_PATH.write_text(json.dumps(db, indent=4) + "\n", encoding="utf-8")
    print(f"patched {len(db)} entries (compiler -> {tc}/xtensa-esp32s3-elf-*)")


if __name__ == "__main__":
    main()