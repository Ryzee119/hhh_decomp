#!/usr/bin/env python3
"""Build Hugo's House of Horrors v2.0 (HHH.EXE) and verify its SHA-256."""

from __future__ import annotations

import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent
SRC_DIR = REPO_ROOT / "src"
INC_DIR = REPO_ROOT / "include"
TOOLS_DIR = REPO_ROOT / "tools"
MSDOS_EXE = TOOLS_DIR / "msdos" / "msdos.exe"
QC20_DIR = TOOLS_DIR / "qc20"
BUILD_DIR = REPO_ROOT / "build"

UNITS = [
    "globals",
    "unit0",
    "unit1",
    "unit2",
    "mouse",
    "sound",
    "unit3",
    "unit4",
]

CFLAGS = ["/c", "/AS", "/Gs", "/G0", "/Ox"]
LFLAGS = ["/STACK:8192", "/MAP"]

# 9-byte EOF overlay appended after the MZ image (outside e_cp/e_cblp & e_csum)
EOF_OVERLAY = bytes.fromhex("36 15 90 22 ef 90 ef 15 22")
EXPECTED_SIZE = 114_419
EXPECTED_SHA256 = "daf35a5b39aed12449badb6a46070a69d29ff5f51e018d571b7c2acfc553ff17"


def run_dos(exe: str, args: list[str], cwd: Path, env: dict[str, str]) -> None:
    cmd = [str(MSDOS_EXE), exe, *args]
    proc = subprocess.run(
        cmd,
        cwd=str(cwd),
        env=env,
        stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="cp437",
        errors="replace",
    )
    if proc.returncode != 0:
        if proc.stdout:
            print(proc.stdout, file=sys.stderr)
        sys.exit(f"Command failed ({proc.returncode}): {exe} {' '.join(args)}")


def main() -> int:
    if not MSDOS_EXE.is_file():
        sys.exit(f"Missing MS-DOS Player: {MSDOS_EXE}")
    if not (QC20_DIR / "BIN" / "QCL.EXE").is_file():
        sys.exit(f"Missing QuickC 2.00 toolchain: {QC20_DIR}")

    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    out_exe = BUILD_DIR / "HHH.EXE"
    out_map = BUILD_DIR / "HHH.MAP"

    # Stage everything into one temporary directory and use only relative 8.3
    # paths inside DOS so the build works regardless of host path length.
    stage = Path(tempfile.mkdtemp(prefix="hhh_"))
    try:
        shutil.copytree(QC20_DIR / "BIN", stage / "BIN")
        shutil.copytree(QC20_DIR / "INCLUDE", stage / "INC")
        shutil.copytree(QC20_DIR / "LIB", stage / "LIB")

        for hdr in INC_DIR.glob("*.h"):
            shutil.copy2(hdr, stage / hdr.name.upper())

        env = os.environ.copy()
        env["PATH"] = "BIN"
        env["INCLUDE"] = ".;INC"
        env["LIB"] = "LIB"
        env["TMP"] = "."
        env["TEMP"] = "."

        objs: list[str] = []
        for unit in UNITS:
            src = SRC_DIR / f"{unit}.c"
            dos_src = f"{unit.upper()}.C"
            dos_obj = f"{unit.upper()}.OBJ"
            shutil.copy2(src, stage / dos_src)
            print(f"CC  src/{unit}.c")
            run_dos(r"BIN\QCL.EXE", [*CFLAGS, f"/Fo{dos_obj}", dos_src], stage, env)
            objs.append(dos_obj)

        obj_lines = [
            f"{obj} +" if i < len(objs) - 1 else obj
            for i, obj in enumerate(objs)
        ]
        lnk_text = "\r\n".join([*obj_lines, "HHH.EXE", "HHH.MAP", "SLIBCE.LIB", ";"]) + "\r\n"
        (stage / "LINK.LNK").write_text(lnk_text, encoding="ascii")

        print(f"LD  build/HHH.EXE ({len(objs)} objects)")
        run_dos(r"BIN\LINK.EXE", [*LFLAGS, "@LINK.LNK"], stage, env)

        built = (stage / "HHH.EXE").read_bytes() + EOF_OVERLAY
        out_exe.write_bytes(built)
        if (stage / "HHH.MAP").is_file():
            shutil.copy2(stage / "HHH.MAP", out_map)
    finally:
        shutil.rmtree(stage, ignore_errors=True)

    actual_size = out_exe.stat().st_size
    actual_sha = hashlib.sha256(out_exe.read_bytes()).hexdigest()
    print(f"SIZE   {actual_size:,} bytes (expected {EXPECTED_SIZE:,})")
    print(f"SHA256 {actual_sha}")

    if actual_size != EXPECTED_SIZE or actual_sha != EXPECTED_SHA256:
        print(f"MISMATCH! Expected SHA-256: {EXPECTED_SHA256}", file=sys.stderr)
        return 1

    print("OK: 100% byte-for-byte match!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
