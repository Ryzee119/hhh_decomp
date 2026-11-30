# Hugo's House of Horrors v2.0 — Matching Decompilation

A 100% byte-for-byte matching C89 decompilation of ***Hugo's House of Horrors* v2.0** (1990–1992, David P. Gray / Gray Design Associates) for 16-bit MS-DOS.

- **Target**: `HHH.EXE` (`114,419` bytes)
- **SHA-256**: `DAF35A5B39AED12449BADB6A46070A69D29FF5F51E018D571B7C2ACFC553FF17`
- **Status**: 118 / 118 functions matched (100% byte-identical)

## Disclaimer

This repository contains decompiled C source code and the minimal compiler toolchain needed to reproduce `HHH.EXE` for educational and preservation purposes. **No copyrighted game assets (`.ART`, `.PIX`, `.FON`, `.B`, `.O`, `.OB`, etc.) or original `HHH.EXE` binary are included.** You must supply your own legally obtained copy of *Hugo's House of Horrors* v2.0 to play the compiled executable.

This decompilation, build tooling, and documentation were created with the assistance of AI. While the compiled output is verified byte-for-byte identical to the original `HHH.EXE`, variable names, function names, types, and comments are reconstructed approximations rather than the original author's source code.

## Requirements

- **Windows** (x64)
- **Python 3.10+** (standard library only — no pip packages required)
- **Included in `tools/`**:
  - Microsoft QuickC 2.00 (`QCL.EXE`, `LINK.EXE`, headers, and combined `SLIBCE.LIB`)
  - MS-DOS Player (`msdos.exe`, `i486_x64`) to run the 16-bit DOS toolchain headlessly
- **Optional (to play)**: [DOSBox Staging](https://dosbox-staging.github.io/) or [DOSBox-X](https://dosbox-x.com/)

## Build

```powershell
python build.py
```

This compiles all 8 C translation units (`src/globals.c`, `src/unit0.c`–`unit4.c`, `src/mouse.c`, `src/sound.c`) with `QCL /c /AS /Gs /G0 /Ox`, links with `LINK /STACK:8192 /MAP` against `SLIBCE.LIB`, appends the 9-byte EOF trailer, writes `build/HHH.EXE`, and verifies its exact size and SHA-256 hash.

## Running the Built Game

Copy `build/HHH.EXE` alongside your legally obtained game assets (or mount both directories in DOSBox) and run `HHH.EXE` in DOSBox Staging / DOSBox-X.
