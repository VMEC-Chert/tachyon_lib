# Compilation log: primitive math consolidation

Date: 2026-12-15
Working dir: vmec/external/tachyon_library/source

## Command pattern (per probe)

```sh
cd /local/repos/vmec_repo/vmec/external/tachyon_library/source
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/final_check.cpp
```

`-fsyntax-only` = no codegen/linking; the probes only verify the headers
parse and the functions type-check. Probes live outside the repo
(`/tmp/opencode/`) so nothing extra lands in version control.

## Probe: final_check.cpp (2026-12-15, after POSIT fix)

Exercises: square_root, power, in_range (both direct and wrapper forms),
minimum, clamp_i32, absolute, to_radians, transfer_quantity,
transfer_quantity_all, array_2d_index, v2_i64.

Result: exit 0, no diagnostics.

---

## Reflection split: compiler macros (<tachyon_compiler_reflection.h>) / fat cmdlet values (<tachyon_reflection.h>)

Date: 2026-12-15
Goal: split the overloaded `tachyon_reflection.h` into a macros-only header
included before `tachyon_code_helpers.h`, so code helpers (CUDA/trap macros)
can use `REFLECTION_COMPILER_*` and the fat constexpr values select via
`REFLECTION_*` macros (forceable for compiler quirks).

Files changed in 59a4801 tree (uncommitted at time of log):

* `source/tachyon_compiler_reflection.h` (new, 84 lines): `REFLECTION_COMPILER_MINGW/CLANG/GCC/CUDA/MSVC`, `REFLECTION_PLATFORM_LINUX/WINDOWS/MAC`, `REFLECTION_LITTLE_ENDIAN` from `__clang__`/`__GNUC__`/`__BYTE_ORDER__`/`__NVCC__`/`_MSC_FULL_VER`/`__gnu_linux__`/`_WIN32`/`__APPLE__`/`__MACH__`. GCC guarded by `!REFLECTION_COMPILER_CLANG` (clang defines `__GNUC__`); endian via `__BYTE_ORDER__` per SO 8978935, Windows literal `true`. `#error` guards moved here (no compiler / no OS).
* `source/tachyon_reflection.h`: fat constexpr values only, same namespace/names. Raw selectors replaced: `__MINGW32__` -> `REFLECTION_COMPILER_MINGW`, `__clang__` -> `REFLECTION_COMPILER_CLANG`, `__GNUC__ && !CLANG` -> `REFLECTION_COMPILER_GCC`, `__NVCC__` -> `REFLECTION_COMPILER_CUDA`, `_MSC_FULL_VER` guards -> `REFLECTION_COMPILER_MSVC && !CLANG && !CUDA`, platform `defined()` -> `REFLECTION_PLATFORM_*`. Version payload initializers (`__clang_major__`, `__GNUC__`, `_MSC_FULL_VER`) left raw (values, not selection). `fstring_view`/`cstring`/`version` stay in `tachyon_code_helpers.h` (no `<string_view>` move, no new string type).
* `source/tachyon_code_helpers.h`: 1 include — `#include "tachyon_compiler_reflection.h"` before `PROC`, so `TYON_CUDA_*`/`TYON_BREAK()` see `REFLECTION_COMPILER_*`. Duplicated `/** NOTE: Constexpr...` comment fixed during the edit.
* `source/include_tachyon_lib_core.h`: order `tachyon_compiler_reflection.h` -> `tachyon_code_helpers.h` -> `tachyon_reflection.h`. Extra `tachyon_primitive_containers.h` line added mid-sequence was dropped before final verification.

Probes (out-of-repo, `/tmp/opencode/`; `-fsyntax-only`, no linking):

```sh
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/reflection_split_check.cpp
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/final_check.cpp
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/t2check.cpp
```

`reflection_split_check.cpp` exercises: `reflection::little_endian`,
`platform_linux`, `compiler_gcc/clang/msvc`, `build_os_name`,
`build_git_hash_string`, `build_version`, `REFLECTION_LITTLE_ENDIAN`,
and `static_assert` of the `REFLECTION_COMPILER_*` union.

Results: reflection=0, final=0, t2=0 (no diagnostics).

Notes:

* An early heavy rewrite (new `constexpr_string`, function API, `if constexpr` selection) was reverted — it over-changed the fat header relative to the original shape.
* `reflection::compiler_name`/`compiler_version` are not referenced outside `tachyon_reflection.h` today; the probe intentionally avoids them because MinGW/GCC-no-`__GNU_PATCHLEVEL__` leaves them name-only in the original file.

---

## Date index

* `2026-12-15` — primitive math consolidation probes; reflection split entry (same file).
* `2026-12-15` — reflection split follow-up: fat header now selects via `REFLECTION_*` macros (forceable for compiler quirks).
