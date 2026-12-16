# Compilation log: primitive math consolidation

Date: 2026-12-15 21:29 UTC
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

Date: 2026-12-15 22:31 UTC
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

## Trigonometry -> primitive math: sinus/cosinus/tangent/arcsin/arccos/arctan/arctan2

Date: 2026-12-15 22:40 UTC
Goal: move the trig wrappers (`f32`/`f64`) into `tachyon_primitive_math.h` —
they only need `<cmath>`, same rule as `square_root`/`power`. `sinus`/
`cosinus` were living in `tachyon_math.h:13-24` + `tachyon_math.cpp`; the
other 10 were already declared in primitive math but defined out-of-line
in `tachyon_math.cpp`.

Files changed (commit `f485ac1` tree, uncommitted at time of log):

* `source/tachyon_primitive_math.h`: all 14 trig functions (`sinus`/
  `cosinus`/`tangent`/`arcsin`/`arccos`/`arctan`/`arctan2`, each `f32`+`f64`)
  now `TYON_CUDA_SHARED inline` definitions over `std::*f` — same pattern
  as the `square_root`/`power`/`exponential` block above (no TU needed).
* `source/tachyon_math.h`: `sinus`/`cosinus` declarations removed (file
  already `#include`s primitive math; callers unaffected).
* `source/tachyon_math.cpp`: 14 out-of-line bodies removed, replaced with a
  one-line pointer comment. Matrix/rotation bodies still call
  `sinus`/`cosinus`, now resolved via the primitive header.

Probes (out-of-repo, `/tmp/opencode/`; `-fsyntax-only`, no linking):

```sh
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/trig_check2.cpp
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/final_check.cpp
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/t2check.cpp
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/reflection_split_check.cpp
```

`trig_check2.cpp` exercises all 14 overloads against `tachyon_primitive_math.h` alone.

Results: trig=0, final=0, t2=0, refl=0 (no errors; pre-existing `Winvalid-constexpr`
warnings when including fat `tachyon_math.h` — not caused by this move).

---

## Primitive containers + primitive subsystem validation

Date: 2026-12-15 22:52 UTC
Goal: `tachyon_primitive_containers.h` stubs → working header-only
primitives, then `primitive_validate_subsystems` (pre-init Kahn) so
subsystem order can be proven before `g_allocator` exists.

Files changed (uncommitted at time of log):

* `source/tachyon_primitive_containers.h`: `primitive_allocator`
  (bump+align, POSIT contract, soft nullptr exhaustion),
  `static_allocator<N>` (alignas(16), base/capacity preset),
  `primitive_array<T>` (double-on-full, growth-overflow guard,
  swap/copy/move assignment), `primitive_span<T>` (borrowed).
* `source/tachyon_primitive_subsystems.h` (new): Kahn validator over
  `primitive_span<primitive_subsystem_record>` (`cstring` names),
  `e_primitive_subsystem_error_kind` adds `duplicate_subsystem` +
  `storage_exhausted` (fat draft silently took first name match).
  `BUILD.bazel` hdrs += the new header.
* `source/tachyon_entity.h`: restored to original shape (1-line diff:
  the primitive validator was moved out, not left inline).
* `ai/mallchad/planning/subsystem_validation.md`: current-state updated.

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20`):

```sh
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/primitive_containers_check.cpp   # 0
g++ -std=c++20 -I. /tmp/opencode/primitive_containers_check.cpp -o /tmp/opencode/pc && /tmp/opencode/pc  # all ok
g++ -std=c++20 -I. /tmp/opencode/primitive_validate_check.cpp -o /tmp/opencode/pvc && /tmp/opencode/pvc  # all ok
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/pvc2.cpp  # standalone subsystems-only TU, 0
g++ -std=c++20 -Wno-c++11-compat -fsyntax-only -I. /tmp/opencode/probe_full2.cpp  # fat PCH probe, no errors
```

Results: containers probe all ok; validator probe all ok — valid DAG
(12 nodes, 6 layers matching the fat test), cycle, unknown, self,
duplicate, pool-exhaustion (tiny 64 B pool). `bazel` is not installed
in this env (bin not found) so `bazel run ":tachyon_library_test"`
was not re-run; fat-path coverage is via `probe_full2.cpp` only.

Notes:

* `primitive_allocator::allocate` contracts (null base / negative bytes
  / non-positive alignment) use `TYON_PRIMITIVE_POSIT_*` which is
  `__builtin_trap()` — same hard-trap as `transfer_quantity`'s
  `*sender >= 0`. Exhaustion (pool too small for a legal request) is
  the only soft `nullptr` path. `i_offset == nullptr` is also a
  hard trap by the same POSIT, so the probe never passes it.
* Bump leak-on-grow is accepted (pool `reset()` reclaims). Growth
  past the isize cap fails instead of wrapping.
* `duplicate_subsystem` is new in the primitive twin; the fat
  `entity_validate_subsystems` still takes the first matching name.

---

## Plan execution: one subsystem list (`g_subsystem` holder in `entity.h`)

Date: 2026-12-16 02:37 UTC
Goal: execute `ai/mallchad/planning/subsystem_validation.md` end-to-end —
one subsystem input, one table, one validator, one output.
Self-registration per module, fallback read-through, per-subsystem
self-serve validation, hard trap at boot.

Files changed (uncommitted at time of log):

* `source/tachyon_entity.h` — `+ #include "tachyon_primitive_subsystems.h"`;
  deleted `entity_subsystem` struct, `entity_context.subsystems`,
  `entity_register_args`, `entity_register_subsystem()`, and the whole
  fat Kahn (`entity_validate_subsystems` + `entity_subsystem_*` structs +
  `e_entity_subsystem_error_kind`). Added the `g_subsystem` static holder:
  `subsystem_context` (pool + `static_records` + parallel `static_ids`
  + cached `validation`), `g_subsystem()` function-local static,
  `primitive_subsystem_uid_encode/decode`, `g_subsystem_add()` /
  `g_subsystem_table()` / `subsystem_validate()` /
  `subsystem_validate_self()` (bool) / `subsystem_validate_self_checked()`
  (POSIT trap) / `g_subsystem_reset()`, plus read-through fallbacks
  `subsystem_lookup_name()` / `subsystem_lookup_id_by_name()`.
  `entity_context` keeps only `names` (entity-name registry untouched);
  `entity_lookup_name`/`entity_lookup_id_by_name` unchanged (they serve
  entity names, not subsystem names).
* `source/tachyon_primitive_subsystems.h` — added
  `primitive_subsystem_uid` (16-byte uid stamp, bytes so the header stays
  zero fat deps; encode/decode live fat-side). No longer references the
  deleted fat validator; comment names the Kahn discipline directly.
* `source/tests/ai_generated/entity_subsystem_order.cpp` — re-pointed at
  the one table + one validator: `g_subsystem_reset` → borrowed dep
  spans → `g_subsystem_add` ×13 → `subsystem_validate()` (order 13,
  layers 6) → per-subsystem `subsystem_validate_self()` ×13 →
  horizontal layer print via `nodes[i].name` → `g_subsystem_reset`.
  Same invented spec (no real init inventory yet).
* `source/tachyon_primitive_containers.h` — uncommitted proto state kept
  (bump allocator, doubling grow, reset reclaims; copy-semantics note
  unchanged: assignment shares storage).

Probes (out-of-repo `/tmp/opencode/exec_probe/`, `g++ -std=c++20`):

```sh
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/exec_probe/probe.cpp      # 0
g++ -std=c++20 -I. /tmp/opencode/exec_probe/probe.cpp -o probe && ./probe  # 0 (DAG 4/4, cycle invalid)
g++ -std=c++20 -Wno-c++11-compat -fsyntax-only -I. /tmp/opencode/exec_probe/probe_full2.cpp  # 0
g++ -std=c++20 -I. /tmp/opencode/exec_probe/probe_full2.cpp -Wno-c++11-compat -o probe_full2 && ./probe_full2  # 0 (4 layers, lookup, encode/decode, checked self-serve)
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/pvc2.cpp /tmp/opencode/primitive_containers_check.cpp /tmp/opencode/primitive_validate_check.cpp  # 0 each
g++ -std=c++20 -I. /tmp/opencode/pvc2.cpp -o pvc2_bin && ./pvc2_bin      # 0
g++ -std=c++20 -I. /tmp/opencode/primitive_containers_check.cpp -o pc && ./pc  # all ok
g++ -std=c++20 -I. /tmp/opencode/primitive_validate_check.cpp -o pvc && ./pvc  # all ok (3712/64 KiB)
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/final_check.cpp /tmp/opencode/t2check.cpp /tmp/opencode/reflection_split_check.cpp /tmp/opencode/trig_check2.cpp /tmp/opencode/cont_check.cpp  # 0 each
```

Results: primitive probe all ok; fat probe all ok (layers 0..3, read-through
lookup `math`, uid round-trip, checked self-serve, reset-empties). Prior
container/validator probes all ok unchanged. `bazel` is not installed in
this env (bin not found) so `bazel run ":tachyon_library_test"` was not
re-run; fat-path coverage is via `probe_full2.cpp` only.

Notes:

* `g_subsystem()` is a function-local static in `tachyon_entity.h` (the
  plan's "lives in entity.h" — no `.cpp` home, no new file). One object
  program-wide, first call constructs, no init-order fiasco.
* The `uid` per row is minted by `uuid_generate()` at registration
  (same as the old fat path); do not mint in module init code. The
  baked-file path from the plan is not built yet; `primitive_subsystem_uid`
  bytes make it lossless when it is.
* `subsystem_validate_self` recovers direct deps from reverse edges
  (`dependents`), so it works off the validated output alone.
* `entity_lookup_*` fallback wiring is the two thin
  `subsystem_lookup_*` wrappers; the substrate funcs themselves are
  unchanged (entity names, not subsystem names).

---

## Date index

* `2026-12-15 21:29 UTC` — primitive math consolidation probes; reflection split entry (same file).
* `2026-12-15 22:31 UTC` — reflection split follow-up: fat header now selects via `REFLECTION_*` macros (forceable for compiler quirks).
* `2026-12-15 22:40 UTC` — trig move: all 14 trig wrappers into primitive math (inline).
* `2026-12-15 22:52 UTC` — primitive containers + primitive subsystem validation (pre-init Kahn).
* `2026-12-16 02:37 UTC` — plan execution: one subsystem list (holder in `entity.h`, self-registration, self-serve, dedup).
