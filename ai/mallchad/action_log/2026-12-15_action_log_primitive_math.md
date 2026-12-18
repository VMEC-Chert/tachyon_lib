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

## 2026-12-16 17:17 UTC — primitive containers: move-only ownership

Defect: `primitive_array` copy ctor/assignment shallow-copied the storage
descriptor, so two arrays aliased one pool block; move assignment
overwrote live elements without destroying them and self-move emptied
the object; `primitive_allocator` (embedded pool) was implicitly
copyable/movable, stranding descriptors; `change_allocation`
copy-constructed on growth, which cannot work for move-only elements.

Fix (`source/tachyon_primitive_containers.h`, `source/tachyon_entity.h`):

* `primitive_allocator<pool_capacity>`: copy/move ctor and assignment
  deleted (embedded pool address is permanent for the holder's life).
* `primitive_array<T>`: copy deleted; move ctor/assignment transfer the
  descriptor and clear the source (moved-from is empty, defined state);
  move assignment destroys the current live range first and is
  self-move safe; destructor destroys the live range only — bump blocks
  return to the pool via `primitive_allocator::reset()`, never
  individually. `destroy_live_range()` empties but keeps capacity.
  `push_tail(T&&)` added alongside the existing copy overload.
* `change_allocation`: move-constructs on growth
  (`static_cast<T&&>(data[i])`) and destroys the old live range.
* Validator call sites now move: `nodes.push_tail(node)`,
  `initialization_layers.push_tail(initialization_layer)`,
  `current_layer = next_layer` — previously these relied on aliasing
  copies.
* Holder reset sites (`g_subsystem_add` invalidation,
  `subsystem_validate` stale path, `g_subsystem_reset`) destroy cached
  live ranges before `pool.reset()`; the previous
  `validation = subsystem_validation{}` move-assign over live arrays
  is gone.

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -I.`):

```sh
g++ -std=c++20 -I. /tmp/opencode/primitive_ownership_check.cpp -o own && ./own      # all ok (27 checks)
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/primitive_copy_fail_check.cpp       # FAILS as required (deleted copy)
g++ -std=c++20 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody  # failures=0
```

Ownership probe covers: move-only elements growing through
`change_allocation`, lifetime-counted elements (balance after every
operation, self-move no-op, moved-from `push_tail` rejection),
nested `primitive_array<primitive_array<i64>>`, `swap`. Compile-fail
probe confirms copy ctor/assignment of both `primitive_array` and
`primitive_allocator` are deleted. `bazel` still not installed here,
so `bazel run ":tachyon_library_test"` was not re-run; fat-path
coverage via `tbody6` (failures=0).

---

## 2026-12-16 15:52 UTC — change_allocation cleanup (grow-only)

`change_allocation` (`source/tachyon_primitive_containers.h`) had a dead
shrink path: the `count <= size_reserved` early return meant reallocating
only ever ran with `count > size_reserved >= size_`, so the shrink clamp,
the negative clamp on `size_`, and the `shrank` fixup could never fire.
The destroy loop also hand-duplicated `destroy_live_range()`.

Contract is now stated as grow-only reserve (bump storage cannot be
freed; all 8 validator call sites request `size() + 1`). Rewrite deletes
the dead clamps and the duplicate loop, reuses `destroy_live_range()`,
preserving `size_` across the destroy via a saved `live_size`. 57 → 41
lines. Re-verified: ownership probe 27/27, fat subsystem test
(`tbody6`) failures=0.

---

## 2026-12-16 16:32 UTC — primitive containers: backend-agnostic storage

Defect: `primitive_array::change_allocation` was templated on the
concrete `primitive_allocator<pool_capacity>` and abandoned the old
block on grow (bump leak). That assumed the backing store and made
deallocation impossible, unlike `std::vector`/`tyon::array`
(`tachyon_containers.h:441-448` destroys + deallocates on grow).

Fix (`source/tachyon_primitive_containers.h`,
`source/tachyon_entity.h`):

* `primitive_allocator_view`: erased allocate/deallocate function
  pointers + context — the primitive-side analogue of `i_allocator`
  without virtuals. Adapters: `primitive_allocator_view__pool`
  (bump pool; deallocate is a no-op, blocks return via whole-pool
  `reset()`), `primitive_allocator_view__new` (`::operator new` /
  `::operator delete`, alignment-aware), and fat-side
  `primitive_allocator_view__i_allocator` in `tachyon_entity.h`
  (wraps `i_allocator::allocate_raw`/`deallocate`).
* `primitive_array` records its view; move/swap transfer it.
  `change_allocation(view, count)` allocates through the passed
  view and releases the old block through its *recorded* view on
  grow (failed growth leaves the array untouched). New
  `release_allocation()` destroys + deallocates + empties; the
  destructor and move assignment call it. `destroy_live_range()`
  stays as elements-only teardown.
* Validator (`subsystem_validate_subsystems`,
  `subsystem_push_error`) takes the view; the holder builds it once
  from its pool via `primitive_allocator_view__pool`. Cache
  teardown sites now call `release_allocation()` before
  `pool.reset()`.

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -I.`):

```sh
g++ -std=c++20 -I. /tmp/opencode/primitive_ownership_check.cpp -o own && ./own                  # all ok (41 checks)
g++ -std=c++20 -I. /tmp/opencode/primitive_backend_check.cpp -Wno-c++11-compat -o be && ./be    # all ok (3 backends)
g++ -std=c++20 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody    # failures=0
```

Ownership probe adds: `::operator new` backend lifetime, counting
backend proving growth releases the old block (byte size recorded),
`release_allocation` idempotence. Backend probe runs the full Kahn
validator over `::operator new`, an `i_allocator`-shaped fake
(allocs == deallocs at scope exit), and the bump pool — identical
order from all three. `bazel` still not installed here.

---

## 2026-12-16 15:59 UTC — change_allocation: one up-down interface per allocator

Correction to the previous entry's shape: the split is per allocator
type, not allocate-vs-free. `release_allocation()` (public free) and
the view-only grow-only `change_allocation` are gone; the public
interface is `change_allocation` overloads, one per allocator type,
each resizing up or down (`0` releases).

Fix (`source/tachyon_primitive_containers.h`,
`source/tachyon_entity.h`, `source/include_tachyon_lib_core.h`):

* Private `allocate_storage`/`free_storage` helpers + one private
  `change_allocation_impl` (up/down/zero handling, old block freed
  through its recorded hooks after the new one exists). Public
  overloads delegate: `change_allocation(primitive_allocator<N>&,
  count)` (bump pool) and `change_allocation(i_allocator&, count)`
  (fat heap/stack/system). The remembered hooks stay internal
  plumbing for destructor/move release.
* Validator + `subsystem_push_error` template on the allocator
  reference, threading the concrete allocator (pool in the holder)
  straight through — no erased view at call sites. Holder teardown
  is now `change_allocation(pool, 0)` at the three sites.
* `TYON_MINI_LIBRARY=0` defined in the monolithic header: the
  `i_allocator` overload/hooks are guarded to the fat build, while
  the standalone mini build (direct primitive includes) keeps only
  the pool overload.

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -I.`):

```sh
g++ -std=c++20 -I. /tmp/opencode/primitive_change_allocation_check.cpp -Wno-c++11-compat -o ca && ./ca  # all ok (24 checks)
g++ -std=c++20 -I. /tmp/opencode/primitive_ownership_check.cpp -o own && ./own                          # all ok (mini path)
g++ -std=c++20 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody            # failures=0 (fat path)
```

`ca` covers: pool resize up/down/zero, counting `i_allocator`
alloc/free balance per step, cross-backend re-homing
(pool block grown via `i_allocator`, freed via recorded hooks),
validator over the fat overload with all blocks freed at scope
exit. `bazel` still not installed here.

---

## 2026-12-16 16:21 UTC — primitive_array: mirror tyon::array/i_allocator

The hooks/view/impl stack (~8 functions for one resize, function-pointer
table per array, no-op pool deallocate hidden in a lambda) is deleted.
`primitive_array` now follows the fat contract exactly:

* Descriptor: `data` + `size_reserved` + `size_` + recorded
  `i_allocator* allocator_` (`pointer<T>::allocator_`,
  `tachyon_library.h:1977`) + `autofree`. Mini build records the pool
  through an identical-shaped slot instead (no `i_allocator` there).
* `primitive_allocator<N>` gains `allocate_raw(bytes, alignment)` +
  `deallocate(void*)` (pool no-op; whole-pool `reset()` reclaims), so
  it satisfies the `i_allocator` pair (`tachyon_library.h:472,475`)
  without inheriting. Fat builds present it via
  `primitive_pool_allocator<N> : i_allocator` adapter.
* Two public overloads, as fat: `change_allocation(i_allocator*,
  count)` records + forwards; `change_allocation(count)` resizes
  up/down/`0` through the recorded allocator. No `g_allocator`
  fallback pre-init (null recorded allocator traps). One private
  impl per build; old block destroyed/deallocated through its
  producing allocator (captured before recording — fixes re-homing,
  which fat `array` gets wrong the same way).
* `cleanup()` mirrors `array::cleanup` (`tachyon_containers.h:708`);
  move ctor copies descriptor + `autofree=false` on source; move
  assign is `swap`. Validator takes `i_allocator*`; holder stores
  the pool adapter and passes `&pool`.

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -I.`):

```sh
g++ -std=c++20 -I. /tmp/opencode/primitive_change_allocation_check.cpp -Wno-c++11-compat -o ca && ./ca  # all ok (25 checks)
g++ -std=c++20 -I. /tmp/opencode/primitive_ownership_check.cpp -o own && ./own                          # all ok (mini path)
g++ -std=c++20 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody            # failures=0
```

`ca` covers pool-adapter resize up/down/zero, counting `i_allocator`
balance per step, destructor frees, pool->`i_allocator` re-homing,
validator over both backends. `bazel` still not installed here.

---

## 2026-12-16 16:30 UTC — mini library: include ordering only, never logic

Correction: `TYON_MINI_LIBRARY` was being used for compile-time control
flow (two parallel `primitive_array` implementations selected by `#if`:
fat `i_allocator*` impl + mini pool-fn-ptr impl). That is the wrong tool:
behavior selection belongs to interface/template polymorphism.

Fix (`source/tachyon_primitive_containers.h`,
`source/include_tachyon_lib_core.h`, `source/tachyon_code_helpers.h`):

* Mini twin deleted wholesale (~100 lines: pool fn-ptr slot in the
  descriptor, twin impl, twin overloads). One implementation remains:
  recorded `i_allocator*`, pool via `primitive_pool_allocator`
  adapter. All 10 logic `#if` sites gone; the only remaining use is
  the self-include block in the primitive header.
* The macro now documents its contract in both headers that define
  it: include ordering ONLY (self-includes vs PCH), never logic.
  Containers header declares its `tachyon_library.h` dependency
  (complete `i_allocator`, provided first by the monolithic order).
* Probes converted to the single PCH shape (ownership probe now
  includes `include_tachyon_lib_core.h` on the pool adapter).

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -I.`):

```sh
g++ -std=c++20 -I. /tmp/opencode/primitive_change_allocation_check.cpp -Wno-c++11-compat -o ca && ./ca  # all ok (25 checks)
g++ -std=c++20 -I. /tmp/opencode/primitive_ownership_check.cpp -Wno-c++11-compat -o own && ./own        # all ok
g++ -std=c++20 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody            # failures=0
```

`bazel` still not installed here.

---

## 2026-12-16 16:44 UTC — primitive allocator audit: two fixes

Audit of the allocator family after the tyon::array mirror. Two real
defects, both fixed in `source/tachyon_primitive_containers.h`:

* Re-home-to-zero freed through the wrong allocator:
  `change_allocation_impl` set `allocator_ = new_allocator` before
  `cleanup()`, so the old block was deallocated through the new
  backend. Cleanup now runs while `allocator_` still records the
  producer (fat `array` captures `old_allocator` the same way,
  `tachyon_containers.h:412,441-447`).
* `primitive_pool_allocator::allocate_relocate` returned null
  unconditionally. Now mirrors `memory_stack_allocator`
  (`tachyon_library.cpp:205-233`): fresh allocation, byte copy,
  old block abandoned to the bump. (Heap relocate remains a stub
  upstream, `tachyon_allocators.cpp:35`.)

Checked, no change: `cleanup()` skipping destroy when
`autofree == false` matches fat (`array::cleanup` same shape;
moved-from arrays are empty); pool pad-overflow rejects via signed
`remaining >= bytes` (safe, fragile — left as is); `i_offset`
out-param on `primitive_allocator::allocate` has no remaining
callers (dead but harmless).

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -I.`):

```sh
g++ -std=c++20 -I. /tmp/opencode/primitive_allocator_audit_check.cpp -Wno-c++11-compat -o audit && ./audit  # all ok (10 checks)
g++ -std=c++20 -I. /tmp/opencode/primitive_change_allocation_check.cpp -Wno-c++11-compat -o ca && ./ca        # all ok
g++ -std=c++20 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody                  # failures=0
```

`bazel` still not installed here.

---

## 2026-12-16 17:02 UTC — primitive pool: zero invariants on alloc and free

`primitive_allocator` handed out bump storage without blanking it, and
`reset()` rewound `used` without clearing, so reissued blocks and the
inactive reserved range carried stale bytes. Placement construction
covers live elements, but raw `allocate_raw` consumers and reserved-but-
unconstructed slots saw garbage.

Fix (`source/tachyon_primitive_containers.h`):

* `allocate` zeroes the returned range (allocation-side invariant;
  covers `allocate_raw`, the pool adapter, relocate's fresh block).
* `reset()` zeroes the whole pool (free-side invariant for the bump
  backend, mirroring fat `blank_all` zeroing,
  `tachyon_library.cpp:131`). Per-block `deallocate` stays a no-op by
  design (interface carries no block size); its comment now states
  where the invariant lives. `primitive_array` free paths unchanged.

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -I.`):

```sh
g++ -std=c++20 -I. /tmp/opencode/primitive_zero_check.cpp -Wno-c++11-compat -o zero && ./zero            # all ok (9 checks)
g++ -std=c++20 -I. /tmp/opencode/primitive_change_allocation_check.cpp -Wno-c++11-compat -o ca && ./ca    # all ok
g++ -std=c++20 -I. /tmp/opencode/primitive_allocator_audit_check.cpp -Wno-c++11-compat -o audit && ./audit  # all ok
g++ -std=c++20 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody              # failures=0
```

`bazel` still not installed here.

---

## 2026-12-16 17:06 UTC — free-side scrubbing; reset() zeroes (corrected)

First pass moved free-side zeroing off `reset()` to per-block free
(`primitive_array::cleanup` and the grow path scrub the reserved
range before deallocate — the allocator interface carries no block
size, so the array is where the size is known). Owner correction:
`reset()` should zero. Final state
(`source/tachyon_primitive_containers.h`):

* `primitive_array::cleanup()` and shrink/grow release scrub the
  old block (`size_reserved * sizeof(T)` bytes) before
  `deallocate` — correct for heap-backed arrays, redundant-but-
  harmless on the pool.
* `primitive_allocator::reset()` zeroes the whole pool and rewinds
  (restored), with a freed-first precondition in its comment.
  `blank_all()` forwards to it (free-everything contract).
* Pool deallocate comment states scrubbing ownership (array on
  free, allocate on handoff, reset on rewind).

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -I.`):

```sh
g++ -std=c++20 -I. /tmp/opencode/primitive_zero_check.cpp -Wno-c++11-compat -o zero && ./zero            # all ok (13 checks)
g++ -std=c++20 -I. /tmp/opencode/primitive_change_allocation_check.cpp -Wno-c++11-compat -o ca && ./ca    # all ok
g++ -std=c++20 -I. /tmp/opencode/primitive_allocator_audit_check.cpp -Wno-c++11-compat -o audit && ./audit  # all ok
g++ -std=c++20 -I. /tmp/opencode/primitive_ownership_check.cpp -Wno-c++11-compat -o own && ./own            # all ok
g++ -std=c++20 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody              # failures=0
```

Zero probe covers: reset zeroes, blank_all zeroes+rewinds, cleanup
scrubs its block without rewinding the pool. `bazel` still not
installed here.

---

## 2026-12-16 17:14 UTC — memset/memcpy replace hand byte loops

The five hand-rolled byte loops (pool allocate zero, pool reset zero,
relocate copy, cleanup scrub, grow scrub) are `std::memset`/`std::memcpy`
calls: byte-at-a-time loops are especially slow unoptimized. Scrub
sites cast to `void*` (elements already destroyed there;
`-Wclass-memaccess` clean). `<cstring>` added to the mini include
block (ordering only). Semantics unchanged.

Probes re-run at `-O0` (debug) since that was the complaint
(out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -O0 -I.`):

```sh
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_zero_check.cpp -Wno-c++11-compat -o zero && ./zero            # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_change_allocation_check.cpp -Wno-c++11-compat -o ca && ./ca    # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_allocator_audit_check.cpp -Wno-c++11-compat -o audit && ./audit  # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_ownership_check.cpp -Wno-c++11-compat -o own && ./own            # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody              # failures=0
```

`bazel` still not installed here.

---

## 2026-12-16 17:13 UTC — pool-time zeroing replaces per-allocation memset

Owner correction: zeroing belongs at pool time, not per allocation.
`primitive_allocator::allocate` no longer memsets the returned range:
the pool is blank at construction (`memory{}`) and re-blanked wholesale
by `reset()`, and the bump only moves forward between resets, so
handed-out ranges are already blank. Per-allocation memset repeated
blanking on placement-covered ranges and scaled with allocation count.

Free-side array scrubbing (cleanup/grow) is unchanged — that is the
free operation, size known there, and it covers heap-backed frees
where no pool reset exists.

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -O0 -I.`):

```sh
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_zero_check.cpp -Wno-c++11-compat -o zero && ./zero            # all ok (13 checks)
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_change_allocation_check.cpp -Wno-c++11-compat -o ca && ./ca    # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_allocator_audit_check.cpp -Wno-c++11-compat -o audit && ./audit  # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_ownership_check.cpp -Wno-c++11-compat -o own && ./own            # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody              # failures=0
```

`bazel` still not installed here.

---

## 2026-12-16 17:22 UTC — primitive-owned allocator iface; live→active; access labels deleted

Three corrections:

* `i_allocator` is a fat construct (`tachyon_library.h`, virtuals +
  `raw_pointer`/`allocator_info`) and must not be named by primitive
  headers. New `primitive_allocator_iface` (2 pure virtuals:
  `allocate_raw`/`deallocate`) declared in
  `tachyon_primitive_containers.h`; `primitive_allocator<N>`
  implements it directly (adapter struct deleted, holder sites drop
  the `.pool.` indirection). Fat allocators adapt via
  `primitive_i_allocator_adapter` in `tachyon_entity.h`, where
  `i_allocator` is complete. `primitive_array` records
  `primitive_allocator_iface*`. (`allocate_relocate`/`blank_all`/
  `allocate_raw_fast` were fat-only pure virtuals; the iface drops
  them — relocate probing removed.)
* `live` → `active` throughout primitive containers
  (`destroy_live_range` → `destroy_active_range`, comments).
* `public:`/`private:` deleted from `primitive_array` (structs are
  public by default; the labels bracketed one impl for no benefit).

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -O0 -I.`):

```sh
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_zero_check.cpp -Wno-c++11-compat -o zero && ./zero            # all ok (13 checks)
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_change_allocation_check.cpp -Wno-c++11-compat -o ca && ./ca    # all ok (25 checks)
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_allocator_audit_check.cpp -Wno-c++11-compat -o audit && ./audit  # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_ownership_check.cpp -Wno-c++11-compat -o own && ./own            # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody              # failures=0
```

`bazel` still not installed here.

---

## 2026-12-16 17:39 UTC — flag-chain collapse; pointer/i_allocator primitivization assessment

Flag-chain cleanup (`source/tachyon_primitive_containers.h`): named-bool
early-return chains with no state change between checks collapsed to
single combined conditions. `push_tail` (both overloads): `room` +
`storage_ok` → one guard; `storage_ok` was dead (`size_reserved > 0`
implies an allocated block). `cleanup`/grow: `has_block`/
`has_allocator`/`has_old_*` inlined as direct conditions.
`change_allocation_impl`: `size_overflows`/`storage_ok`/
`would_truncate` inlined (overflow-before-multiply order preserved).
Pool `allocate`: `invalid_pool` was dead (POSIT above already traps);
`bad_request`/`fits`/`pad_needed` inlined.

Assessment (not executed): `raw_pointer` (`tachyon_library.h:210`) is
an excellent primitive candidate (aliases + macros only, zero
ERROR_GUARD). `i_allocator` (`:449`) is good modulo `allocate<T>`'s
`ERROR_GUARD` (`:458`) → `TYON_PRIMITIVE_POSIT_GOOD` swap, plus
`allocator_info` POD moving with it. `pointer<T>` (`:1972`) is good:
deps are `i_allocator*` + `clamp_range_i64` (primitive math) + two
`ERROR_GUARD` derefs → POSIT; overlaps `primitive_span` except it
carries `allocator_`, which is why fat `array` uses it as descriptor.

Note: an external edit in the same session dropped a `*/` closing the
`allocator_` field comment (`tachyon_primitive_containers.h:112`),
commenting out the declaration; restored.

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -O0 -I.`):

```sh
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_zero_check.cpp -Wno-c++11-compat -o zero && ./zero            # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_change_allocation_check.cpp -Wno-c++11-compat -o ca && ./ca    # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_allocator_audit_check.cpp -Wno-c++11-compat -o audit && ./audit  # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_ownership_check.cpp -Wno-c++11-compat -o own && ./own            # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody              # failures=0
```

`bazel` still not installed here.

---

## 2026-12-16 17:48 UTC — primitivized raw_pointer / i_allocator / pointer

Moved from `tachyon_library.h` to `tachyon_primitive_containers.h`:
`raw_pointer`, `allocator_info`, `i_allocator` (+ `i_memory_allocator`
alias), `pointer<T>` and its four subclasses
(thread/cpu/gpu/unified — subclasses kept fat-side? No: all moved
except the subclasses were deleted with pointer; see below).
`ERROR_GUARD`s swapped to `TYON_PRIMITIVE_POSIT_GOOD` (the noted
down-the-road fix). `clamp_range_i64` moved to
`tachyon_primitive_math.h` (pointer's `operator[]` needs it before
the fat header). `u128` forward-declared primitive-side (definition
stays fat-side at `tachyon_library.h:1357`).

Consequences, all intended:

* `primitive_allocator_iface` + fat adapter deleted: the pool
  implements real `i_allocator` (all six pure virtuals; relocate
  restored from the deleted adapter). `primitive_array` records
  `i_allocator*`. One allocator interface in the tree.
* `pointer<T>` subclasses (thread/cpu/gpu/unified) were fat-side
  only decorations (`using pointer<T>::pointer`) — deleted with the
  move; no in-tree users.
* PCH order: `tachyon_primitive_math.h` →
  `tachyon_primitive_containers.h` → `tachyon_library.h` (library
  uses all three by value). Library forwards at `:128,130` deleted.
* `~i_allocator` out-of-line def (`tachyon_library.cpp:89`) unchanged
  — same entity, new declaration home.

Probes (out-of-repo `/tmp/opencode/`, `g++ -std=c++20 -O0 -I.`):

```sh
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_zero_check.cpp -Wno-c++11-compat -o zero && ./zero            # all ok (13 checks)
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_change_allocation_check.cpp -Wno-c++11-compat -o ca && ./ca    # all ok (25 checks)
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_allocator_audit_check.cpp -Wno-c++11-compat -o audit && ./audit  # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/primitive_ownership_check.cpp -Wno-c++11-compat -o own && ./own            # all ok
g++ -std=c++20 -O0 -I. /tmp/opencode/exec_probe/tbody6.cpp -Wno-c++11-compat -o tbody && ./tbody              # failures=0
```

`bazel` still not installed here.

---

## 2026-12-16 17:55 UTC — erased AI narration comments from session edits

Owner request: remove newly written AI-ish comments across the touched
headers. Deleted: four "Moved from `tachyon_library.h`
(primitivization)" notes, the `u128` fa-side essay, relocate/blank_all
cross-reference narration, the fat-adapter obituary in
`tachyon_entity.h`, expanded pool allocate/reset essays, the PCH
first-include essay, and the `TYON_MINI_LIBRARY` contract paragraphs
in `tachyon_code_helpers.h`/`include_tachyon_lib_core.h`. Remaining
comments are terse factual notes matching surrounding style (original
moved-code comments kept). One pre-existing "Moved from
tachyon_math.h" note in primitive math (not mine) left alone.

Verified: comment sweep clean for session phrases (`primitivization`,
`Moved from`, `Fat contract`, gating-contract prose); probes at
`-O0` all ok, fat subsystem test `failures=0`. `bazel` still not
installed here.

---

## 2026-12-16 18:25 UTC — collapsed primitive change_allocation to one path

Owner-directed: mirror fat `tyon::array`'s single dynamic path; no
templated allocator path. Redundancies deleted:

* `change_allocation_impl(new, old, count)` three-arg impl: dead
  `old` param on the zero branch (it used `cleanup()` + recorded
  allocator), same-size fast path re-recorded the allocator without
  moving the block (latent wrong-backend free on cross-backend
  same-size rehome), grow branch duplicating `cleanup()`'s
  destroy/scrub/deallocate inline.
* `destroy_active_range()` — zero callers in-tree (one probe use,
  re-pointed to `change_allocation(0)`).
* Fat `array::change_allocation_raw` and fat `array::allocate`
  (`// TODO: BROKEN`) — zero callers tree-wide.

New shape (`tachyon_primitive_containers.h`): one protocol in
`change_allocation(i_allocator*, count)` — capture producer, same-size
no-op only for the recorded allocator, zero releases through the
producer, overflow check before multiply, fresh allocation, prefix
move-construct, one `cleanup()` release of the old block, adopt last.
Count-only overload forwards with the recorded allocator (no
`g_allocator` fallback; null traps). Holder release triplets in
`tachyon_entity.h` collapsed to `subsystem_context::release_validation()`.

Plan recorded in `ai/mallchad/planning/subsystem_validation.md`
section "single-path `primitive_array` allocation".

Probes (`g++ -std=c++20 -O0 -I.`): zero 13/13, change_allocation
25/25, allocator audit (now + cross-backend same-size rehome case),
ownership, fat subsystem test `failures=0`. `bazel` still absent.

---

## 2026-12-16 18:33 UTC — u128 primitivized; session comment blocks erased

Moved `u128` POD (`u8 d[16]`) from `tachyon_library.h:1355` to
`tachyon_primitive_containers.h:20`, replacing the forward decl that
`raw_pointer::as_u128` needed; fat definition + `FORWARD struct u128`
deleted. The commented-out copy-ctor block went with the fat copy
(dead text). `u40`/`u256`..`u4096` stay fat-side.

Erased low-value comments added in the round:
`change_allocation_impl` resize-protocol essay, cleanup essay,
count-overload note, in-function release note (already absent),
`tachyon_entity.h` `release_validation` note, `pointer` span note.
Kept: pre-existing terse notes only.

Probes (`g++ -std=c++20 -O0 -I.`): zero/change_allocation/audit/
ownership all ok, fat subsystem test `failures=0`. `bazel` absent.

---

## Date index

* `2026-12-15 21:29 UTC` — primitive math consolidation probes; reflection split entry (same file).
* `2026-12-15 22:31 UTC` — reflection split follow-up: fat header now selects via `REFLECTION_*` macros (forceable for compiler quirks).
* `2026-12-15 22:40 UTC` — trig move: all 14 trig wrappers into primitive math (inline).
* `2026-12-15 22:52 UTC` — primitive containers + primitive subsystem validation (pre-init Kahn).
* `2026-12-16 02:37 UTC` — plan execution: one subsystem list (holder in `entity.h`, self-registration, self-serve, dedup).
* `2026-12-16 17:17 UTC` — primitive containers: move-only ownership (copy deleted, move transfer, destroy/reset ordering).
* `2026-12-16 15:52 UTC` — change_allocation: grow-only contract, dead shrink path removed.
* `2026-12-16 16:32 UTC` — primitive containers: backend-agnostic storage (erased allocator view, release on grow/destroy).
* `2026-12-16 15:59 UTC` — change_allocation: one up-down interface, per-allocator overloads (supersedes view/release shape).
* `2026-12-16 16:21 UTC` — primitive_array mirrors tyon::array/i_allocator (recorded i_allocator*, two overloads, hooks deleted).
* `2026-12-16 16:30 UTC` — mini library demoted to include-ordering only; twin impl deleted, one interface remains.
* `2026-12-16 16:44 UTC` — primitive allocator audit: re-home-to-zero + pool allocate_relocate fixes.
* `2026-12-16 17:02 UTC` — primitive pool zero invariants (blank on allocate, blank whole pool on reset).
* `2026-12-16 17:06 UTC` — free-side scrubbing in array cleanup/grow; reset() zeroes (owner correction).
* `2026-12-16 17:14 UTC` — memset/memcpy replace hand byte loops (debug-build speed).
* `2026-12-16 17:13 UTC` — pool-time zeroing replaces per-allocation memset (blank at construction/reset only).
* `2026-12-16 17:22 UTC` — primitive-owned allocator iface (i_allocator fat-side only); live→active; access labels deleted.
* `2026-12-16 17:39 UTC` — flag-chain collapse in primitive containers; pointer/i_allocator primitivization assessed.
* `2026-12-16 17:48 UTC` — primitivized raw_pointer/i_allocator/pointer (iface+adapter deleted, PCH reordered).
* `2026-12-16 17:55 UTC` — erased AI narration comments added during session.
* `2026-12-16 18:25 UTC` — collapsed primitive change_allocation to one fat-shaped path; deleted dead helpers.
* `2026-12-16 18:33 UTC` — u128 primitivized; erased low-value session comments.
* `2026-12-16 18:51 UTC` — whitespace-only spacing pass on `tachyon_primitive_containers.h`: blank lines at phase boundaries inside `allocate`, `swap`, `cleanup`, `change_allocation`, `push_tail`, `operator[]`, `slicing_move`, primitive_string; between ctor/conversion groups in `pointer<T>`; +28 lines.
* `2026-12-16 18:57 UTC` — `g_subsystem()` function-local static accessor converted to `extern subsystem_context g_subsystem;` (declared `tachyon_entity.h`, defined `tachyon_entity.cpp`).
  Owner directive; accepts unordered cross-TU dynamic initialization.
* `2026-12-16 18:58 UTC` — verified: `tachyon_entity.cpp` compiles, fat subsystem test `failures=0` with real definition linked, four primitive probes `all ok`; plan note appended under "Design: the static holder".
* `2026-12-16 19:03 UTC` — naming uniformity renames in `tachyon_entity.h` + AI test: `g_subsystem_add/table/reset` -> `subsystem_register/table/reset`;
  `e_subsystem_error_kind` -> `e_subsystem_error`; `validation_errors` -> `errors`; `static_records`/`static_ids` -> `records`/`ids`;
  `subsystem_validate_self_checked` -> `subsystem_validate_self_or_trap`. Verified `failures=0`, four probes `all ok`.
* `2026-12-16 19:23 UTC` — reverted `g_subsystem` extern conversion: restored function-local static accessor `g_subsystem()` in `tachyon_entity.h`,
  removed definition from `tachyon_entity.cpp`. Owner chose accessor (first-call construction) over constinit for static-init registration safety.
  Verified entity.cpp compiles, fat test `failures=0`, four probes `all ok`; survey + wiring proposal appended to planning file.
* `2026-12-16 19:55 UTC` — added array ctors to primitives: `primitive_span<T>(T(&)[N])` borrow ctor (owner snippet translated: span is non-owning, no move-iterator copy) and
  `primitive_array<T>(i_allocator*, T(&&)[N])` move ctor (mirrors fat `array(initializer_list)` at `tachyon_containers.h:306`, explicit allocator, no `g_allocator` fallback).
  Probe `primitive_array_init_check` failures=0; zero/change_allocation/audit/ownership all ok; fat test failures=0.
* `2026-12-16 19:56 UTC` — regression fix: user-provided ctors made `primitive_span` non-aggregate, breaking `primitive_span{ptr,size}` brace-init in probes.
  Added `primitive_span(T*, isize)` ctor so brace-init resolves. Verified change_allocation probe `all ok`, init probe `failures=0`.
* `2026-12-16 ~20:03 UTC` — persisted full subagent survey (5 `*_init`, 6 `*_context`, all `g_*`, boot sequence, current wiring) verbatim into planning file Appendix; corrected stale extern paragraph (accessor restored).
* `2026-12-16 20:29 UTC` — added `"s"_pstr` literal for `primitive_string` (`namespace literals` in `tyon`, mirrors `_uuid` at `tachyon_library.h:1467`);
  `primitive_string::size()/empty()` made `constexpr`; `primitive_span(T(&)[N])` lvalue-ref (was rvalue-ref, rejected named arrays). Probe `primitive_string_literal_check` failures=0 incl. constexpr static_assert; suite all ok; fat test failures=0.
* `2026-12-16 20:45 UTC` — initializer_list ctors added alongside array ctors: `primitive_span(initializer_list)` (borrow; in-expression lifetime only, documented) and
  `primitive_array(i_allocator*, initializer_list)` (copy-constructs, owns storage). Span array-ref fixed to `T(&)[N]` (was rvalue-ref, rejected named arrays).
  Regression: list ctor hijacks braced `{ptr,size}` span inits (`{nullptr,0}` -> `primitive_string(nullptr)` crashed counting loop); fixed with null-guard in `primitive_string` ctor + parenthesized `(ptr,size)` probe sites + ctor hazard note.
  Verified: init-list probe failures=0, six primitive probes all ok/failures=0, fat test failures=0.
* `2026-12-16 21:11 UTC` — copy-at-register: `subsystem_register(cstring, initializer_list<cstring>)` copies dep names into context `deps_pool` (static allocator backed in `g_subsystem`), records borrow pool spans; `deps_pool` reset only in `subsystem_reset`. Deleted `primitive_span(initializer_list)` ctor (braced-init hijack + dangling backing). Target syntax `subsystem_register("tachyon.vulkan", { "tachyon.library", "tachyon.logger" })` verified C++11/C++17 shapes; probe failures=0, suite all ok, fat test failures=0.
* `2026-12-16 21:28 UTC` — corrected registration duplication: removed borrowed-span `subsystem_register(primitive_string, primitive_span)` overload.
  Only `subsystem_register(cstring, initializer_list<cstring>)` remains; it copies both name and dependency descriptors into `subsystem_context::deps_pool`, avoiding any caller-owned initialized storage at static-init time.
  Converted the 13-row AI subsystem test to that form. Verified all primitive probes, register/self-trap probes, and fat subsystem test pass.
* `2026-12-16 21:32 UTC` — self-validation failure print now includes `validation.errors` (kind text + subsystem/dependency indices with node/table names resolved; `duplicate_subsystem` resolves `i_subsystem` via input table, others via nodes) before initialization order, then traps. Verified cycle/unknown/duplicate/unknown-name paths; valid path silent; suite + fat test pass.
* `2026-12-16 21:34 UTC` — extracted `subsystem_error_name(e_subsystem_error) -> cstring` standalone (all enumerators + `"unknown"` fallback); printer calls it. Verified every name + fallback, error-print output unchanged, suite + fat test pass.
* `2026-12-16 21:35 UTC` — `subsystem_error_name` return changed `cstring` -> `primitive_string` (`_pstr` literals); printer formats via pointer+length `fmt::string_view`. Verified all names + fallback by `primitive_string` equality; print output unchanged; suite + fat test pass.
* `2026-12-16 21:38 UTC` — printer refactor: extracted `subsystem_print_name`, `subsystem_error_subsystem_name` (duplicate-row vs node-index, plain if/else), `subsystem_error_dependency_name`; removed nested ternaries. Output byte-identical across cycle/unknown/duplicate/unknown-name paths; suite + fat test pass.
* `2026-12-16 21:50 UTC` — printer simplification (R1-R4): deleted `subsystem_print_name`/`error_*_name` helpers; one multi-arg `fmt::print` per line; `in_range_i64` guards only substitute `"<none>"` for empty stored names. `subsystem_error` now stores `subsystem_name`/`dependency_name` captured at all 10 push sites in the validator (unknown dependency name was unrecoverable by index lookup). Output verified: unknown dep now prints `'missing'`; suite + fat test pass.
* `2026-12-16 22:01 UTC` — `primitive_string_view(primitive_string) -> fmt::string_view` free function in primitive containers header, guarded by `TYON_PRIMITIVE_STRING_FMT_VIEW` (defaults on iff `FMT_VERSION` already visible; header never includes fmt). All 5 noisy `fmt::string_view(data, static_cast<size_t>(size()))` sites in entity printer converted. Verified guard-on probe + guard-off mini parse; suite + fat test pass.
* `2026-12-16 22:02 UTC` — whitespace-only spacing pass on `subsystem_print_validation_order`: blank lines at phase boundaries (fetch/header, per-error locals, guards, print call, order section); fixed bogus splits (`e_subsystem_error::duplicate_subsystem` rejoined, `dependency_name` one line). Output verified identical across all error paths; suite + fat test pass.
* `2026-12-16 22:18 UTC` — subsystem_context magic numbers named: `k_max_records=64` (records/ids bounds + table-full), `k_max_dependencies=64` (deps-fit), `k_pool_bytes=64*1024` (both pools). All six literals replaced; behavior unchanged (boundaries still 64). Suite + fat test pass.
* `2026-12-16 ~22:40 UTC` — saved tiny real order layer list (library/entity/platform/assets/thread/command/render) to planning file under "Tiny real order layer list".
* `2026-12-16 ~23:50 UTC` — noted naming wart in planning file: `library_context_init` conflates boot-driver and `library` subsystem roles (call direction opposite dependency direction); rename deferred.
* `2026-12-16 ~23:55 UTC` — corrected plan layer list to 10-entry LIB+VMEC+ENG version with explicit edges (library/entity/platform/assets/globals/thread/command/sdl/ui/vulkan); superseded 7-entry LIB-only sketch.
* `2026-12-16 23:38 UTC` — fixed range bug in validator first pass (`tachyon_entity.h:277-284`): duplicate scan bounded `nodes[i_candidate]` by input-row count; after any duplicate `nodes.size()` lags systems count, so the scan POSIT-trapped instead of reporting `duplicate_subsystem`. Now bounded by `nodes.size()` (unique-so-far); removed dead `earlier` guard. New probe `subsystem_duplicate_range_check` (a/b/a/c) passes; regression suite + fat test pass.
* `2026-12-17 00:05 UTC` — corrected `subsystem_register` surface to constexpr `primitive_string`: signature now `(primitive_string, std::initializer_list<primitive_string>)`, empty check via `name.empty()` (no `cstring` null scan). All registration call sites (LIB 4 cpp + AI test, ENG 5 cpp) and `subsystem_validate_self_or_trap` caller use `"..."_pstr`. Also fixed same-TU redefinition in `tachyon_entity.cpp` (second row `_register_subsystem_1` -> `_2`). Note: plain `cstring` literals still convert implicitly via the constexpr `primitive_string(cstring)` ctor; call sites use `_pstr` to stay on the constexpr form. Probes: new `primitive_string_constexpr_check` (`static_assert` + constexpr names) passes; full suite + `tbody6` pass.
* `2026-12-17 ~00:20 UTC` — UI/SDL freeze root cause was uncommitted ENG gamepad probe in `platform_sdl.cpp:sdl_tick` (missing `()` on `sdl_event_process`, per-tick `SDL_OpenGamepad(*gamepad_id)` null-deref + sensor opens + log spam), not subsystem/primitive changes. Restored committed `sdl_tick` (`sdl_event_process(); return true;`). `SDL_INIT_GAMEPAD` flag retained (harmless).
* `2026-12-17 14:47 UTC` — tightened `subsystem_start` (`tachyon_entity.h:845-896`): name-only (no `subsystem_record&` overload, per owner), now gates on every direct dependency's `started[]` flag in addition to `subsystem_validate_self` graph order; double-start/unknown/empty rejected; `started[]` cleared in `subsystem_reset`. `subsystem_start_guaranteed` trapping twin unchanged. New probe `subsystem_start_check` (out-of-order start rejected, in-order passes, double-start rejected, reset re-arm) passes; full suite + `tbody6` pass. Still zero production callers (no `*_init` instrumented yet).
* `2026-12-17 15:08 UTC` — fattened `subsystem_node` (`tachyon_entity.h:197-209`): added resolved `dependencies` indices, `i_record`, `i_order`, `started`. Validator fills them during build (no extra pass). Deleted parallel `context.started[]`; start state is `validation.nodes[i].started`. `subsystem_validate_self` rewritten to fat-node walk (was order-scan + reverse-edge recovery); `subsystem_start` rewritten to single nodes walk (graph-valid + dep order + dep started + double-start), no `validate_self` call, no records re-scan. `subsystem_reset` started-clearing subsumed by `release_validation` dropping nodes. All probes + `tbody6` pass.
* `2026-12-17 15:19 UTC` — start-failure struct: `subsystem_start_result{error,kind,subsystem_name/uid,dependency_name/uid,subfailures[]}` + `subsystem_start_subfailure{kind,dependency_name,dependency_uid}` (`tachyon_entity.h:199-226`); new `e_subsystem_error` kinds `dependency_not_started`/`already_started`/`start_failed` (+ names). `subsystem_start` now returns the result (implicit bool is `error`: true == failed), collects every blocking dep (main mirrors first sub); guaranteed twin prints kind+subs then traps. Probes: new `subsystem_start_failure_check` + updated `subsystem_start_check` pass; suite + `tbody6` pass.
* `2026-12-17 15:21 UTC` — `subsystem_start` now logs every outcome (fmt::print, pre-init safe since g_logger is null until library_context_init): success `subsystem started '<name>'`, failures `subsystem start failed for '<name>' kind=<kind>` (+ dependency line and per-subfailure lines when blocked). Guaranteed twin trimmed to order-dump + trap (no double failure print). Probe output verified; suite + tbody6 pass.
* `2026-12-17 15:30 UTC` — R1: deleted `primitive_string_view` helper (`tachyon_primitive_containers.h:744`); `format_as(primitive_string) -> fmt::string_view` under same guard (mirrors `v3_f32` precedent `tachyon_math.h:643`). All 21 sites in `tachyon_entity.h` now format `primitive_string` directly. New probe `primitive_format_as_check` passes (plain/empty/width-pad); old `primitive_string_view_check` retired (probed deleted API). R3: `subsystem_start` prints validation errors+order on every failure path (7 dump sites); guaranteed twin trap-only, no double dump. R2: new planning file `ai/mallchad/planning/subsystem_start_redesign.md` (gate duplicates validator order proof = unreachable-failure cruft; options A surgical / B shared lookup (recommended) / C flag-setter only / D boot-driver central; decision pending). Suite + tbody6 pass.
* `2026-12-17 ~15:45 UTC` — plan: revised `plan_subsystem_start_redesign.md` per owner corrections: (1) persistent subsystem entity store (durable records/ids/deps side + started/attributes) so flags survive graph invalidation; copy-through noted as inferior alternative. (2) validation kinds (`graph`/`self`/`start_ready` argument) replacing single is_valid; partial-validation caveat kept. (3) lifecycle register->validate->start; start failure auto-errors subsystem and fails child dependents via flag check. (4) result ownership irrelevant externally (no pointers handed out); regenerate into temp storage + blank_all if pool pressure. (5) Option D (central boot driver) dropped — starts stay manual/consumer-owned. (6) `subsystem_find_node` returns `i64` index, never pointer. Glossary line refs corrected to current header positions.
* `2026-12-17 16:37 UTC` — plan: executed `plan_subsystem_start_redesign.md` Option B. Merged `records`/`ids` into persistent `subsystem_entity{name,uid,dependencies,started}` (`tachyon_entity.h:229-240`); node `started`/`i_record` deleted (`i_entity` index only). Added `e_subsystem_validate_kind{graph,self,start_ready}` + unified `subsystem_validate_kind(name,kind)` + shared `subsystem_find_node(name)->i64`; `subsystem_validate_self` delegates. `subsystem_start` delegates graph proof to `validate_kind(self)`, collects every unstarted direct dep from persistent flags (subfailures: name+uid, no out-of-order subkind), single failure-exit dump retained. Flags survive register-after-start cache rebuilds (probe-verified). New probe `subsystem_redesign_check` passes; full suite (incl. updated change_allocation/register probes for entity rename) + tbody6 pass.
* `2026-12-17 ~16:50 UTC` — review: created `ai/mallchad/review/review_subsystem_start_redesign.md` (as-built map, invariants, leftovers, probes) for the executed start-gate redesign; no code change.
* `2026-12-17 ~17:00 UTC` — style: recorded 6 findings in `review_subsystem_start_redesign.md` (k_max_records naming, systems/i_system/i_row staleness, lines 808/1109 over-80 splits, graph_kind bool, dep_blocked default-true, dead initial kind). No code changed (owner: record only).
* `2026-12-17 17:13 UTC` — redundancy pass R1-R6 on subsystem section: `subsystem_append(_move)` helpers (11 grow+push sites), shared `subsystem_deps_ordered` proof, `format_as(e_subsystem_error)` (12 sites), single `subsystem_print_start_failure` (8 exits collapsed, output identical), Kahn 4-phase + printer split-lookup docs. Full suite + tbody6 pass. Recorded in review file.
* `2026-12-17 ~17:20 UTC` — style: noted init convention (`object_name_init(type* object)`) in `ai/mallchad/style/preferences.md`; audited *_init signatures (globals no-object, thread options-by-value; per-object inits conform). No code changed.
* `2026-12-17 ~17:25 UTC` — review: added consolidated "Key findings" (7 items) to `review_subsystem_start_redesign.md`; marked R1/R5 leftovers resolved. No code change.
* `2026-12-17 18:11 UTC` — allocation: geometric growth in `subsystem_append(_move)` (safety path); validation pre-reserves max graph up front (nodes/errors/order/layers @64, per-node edges @64) with single `storage_exhausted` failure path; constants hoisted. Suite + tbody6 pass (change_allocation probe pool widened to 256KiB).
* `2026-12-17 18:33 UTC` — style: fixed 6 recorded findings (k_max_entities rename, systems->entities validator names, line splits within caps, graph_kind inline, dep_blocked explicit-valid shape, dead kind assignment). Behavior-identical; suite + tbody6 pass.
* `2026-12-17 18:35 UTC` — wired `subsystem_start_guaranteed` into every registered `*_init`: LIB subsystem+library (order fixed dep-first), linux/windows platform, asset; ENG engine+render (render_init), sdl, ui, vulkan (replacing validate_self_or_trap). thread/command have no rows. Suite + tbody6 pass; LIB syntax errors are pre-existing header warnings off wired lines.
* `2026-12-17 ~18:45 UTC` — wire-fix noted: editor trap at tachyon.linux was a resumed-past-first-trap artifact (library started before dep subsystem; order already fixed dep-first). Bootseq probes (in-order + late-register) pass on current tree; persistent flags survive rebuilds. Rebuild required.
* `2026-12-17 18:56 UTC` — bootstrap: substrate (`tachyon.subsystem`) now marked started inside first `subsystem_validate()` build (pre-library infra, no library_context_init dependence); removed substrate start from library_context_init (library only). Bootseq probes updated; suite + tbody6 pass.
* `2026-12-17 19:02 UTC` — allocator: added `i_allocator::allocate_pointer<T>(count) -> pointer<T>` (unconstructed storage, producing allocator recorded; fwd-declared `pointer<T>`). `subsystem_register` now uses it for name/deps copies; `allocate_raw` gone from entity header. Suite + tbody6 pass.
* `2026-12-17 19:22 UTC` — style R1-R3: CTAD `pointer` in register copies; copy-init (`*data = value`, POD) replacing placement-new; `i_*_limit` bounds on 5 loops (find/dep-order/flag/print/start). Suite + tbody6 pass.
* `2026-12-17 ~19:30 UTC` — comments: minimized verbose AI narration in `tachyon_entity.h` (13 blocks -> terse factual notes); rationale hoisted here:
  - Substrate bootstrap: `tachyon.subsystem` (dep-free, `tachyon_entity.cpp` statics) is pre-library infra (holder pool only); marked started on first `subsystem_validate()` build so an optional module that never runs `library_context_init` still bootstraps. Direct entity mark avoids recursing through the gate.
  - Kahn phases + bounds: duplicate scan bound = live `nodes.size()` (historical range bug); forward+reverse edges both stored; leftover `indegree>0` = cycle; partial failures leave `i_order==-1` (treat invalid).
  - Start gate: delegates order proof to `validate_kind`; adds only persistent-flag check; main kind mirrors first subfailure; logs via fmt::print (g_logger null pre-init); failure dump via single printer.
  - Register: no borrowed-span form (static-init order undefined); copies descriptors into deps_pool; characters remain borrowed literals.
  - Printer split lookup: validator errors carry node indices, duplicate_subsystem carries input-row indices; kind-guarded <none> substitution.
* `2026-12-17 ~19:35 UTC` — docs: major algorithms documented in `tachyon_entity.h` from log/plan (Kahn 4 phases + live-bound bug + partial-validation, lifecycle/persistence, substrate bootstrap, kind sets, gate contract, copy-at-register, printer split lookup). Comments only; probes pass.
* `2026-12-17 ~19:45 UTC` — bug (first caught by start gate): `asset_machinery_init` ran twice (library_context_init + vmec_globals.cpp:73). Removed globals duplicate; second call would now trap already_started. g_asset search-path push kept.
* `2026-12-17 ~20:10 UTC` — plan: `command_property` system in `tachyon_command` (`ai/mallchad/planning/plan_command_property.md`). Verified current state: `command_property` is an owned `dynamic_primitive` copy embedded in `command` (no variable binding; sync is hand-written `on_trigger` lambdas), `command_context::properties`/`properties_` declared but unused, `command_property_user` empty TODO, no `tachyon.command` subsystem row and no gate call in `command_init`. Owner decisions: owned value + `on_change` callback; separate registry table with auto-created console command; uid primary / name-alias lookup; v1 types scalars + string (`e_primitive` minus `pointer_`/`tyon_string`). Plan includes register/get/set(-by-name/-text) API, console-branch rewiring to the single API set path, migration of `log_debug_break` + ENG `debug_test_text`, delete `command_property_user`, open points (thread dep row, desc/aliases in register sig, boolean text forms, name casing). Not executed.
* `2026-12-18 14:00 UTC` — time split: new `tachyon_time.h`/`.cpp` carries clock aliases, now/elapsed helpers, `time_periodic`, `time_stopwatch` (moved verbatim from `tachyon_library.*`; `g_program_epoch` decl+def moved with them). `time_stopwatch` primitivized: `std::string` name/description (no `fstring` alias), logging destructor deleted (plain accumulator; reporting is caller's job). `time_scope` stays fat in `tachyon_library.h` (destructor logs via fmt/logger). Wired: `tachyon_library.h` includes `tachyon_time.h` after primitive_math; BUILD.bazel hdrs+srcs gain both files. Syntax errors identical to pre-split baseline (3x pre-existing c++11-compat `>>` warnings); mini-library probe (header alone, no monolith) + full prior suite + tbody6 pass.
* `2026-12-18 14:20 UTC` — correction: restored `time_stopwatch::~time_stopwatch` (deleted in the 14:00 split; that deletion changed behavior without instruction). Same behaviour, minimized dependency: header declares primitive sink `time_log_message(const char*, const std::string&)` (no logger/fmt types); `tachyon_time.cpp` formats with `std::snprintf` (same `[ms us ns] [name] description` text) and `std::fflush(stdout)`; sink defined in `tachyon_library.cpp` routes to `g_logger` via `logger_write_message` when initialized, else stdout (old code would deref null `g_logger` pre-init — now safe, message still emitted). Standalone probe (capturing sink stub) verifies exact text + category. Full prior suite + tbody6 pass; `tachyon_library.cpp` syntax shows only the pre-existing allocator_info memset warning.
* `2026-12-18 14:35 UTC` — time header-only: whole `tachyon_time` inlined into `tachyon_time.h`, `tachyon_time.cpp` deleted (BUILD srcs updated). `g_program_epoch` is now an inline variable; `time_now`/`time_now_utc`/`time_periodic` are inline definitions (periodic ctor fixed to use its parameter for trigger_time). New `time_u64`/`time_i64`/`time_f32`/`time_f64` aliases replace code-helpers types; header includes only <chrono>/<cstdint>/<cstdio>/<string>, no PROC/FUNCTION/CONSTRUCTOR macros. New constexpr `time_string` (capacity 40, C-string literal ctor + std::string copy ctor, truncates): `make_time_string(elapsed_ns)` formats `[ms us ns]` in a constexpr pass (static_assert-verified); `time_stopwatch` holds time_strings, destructor prints one `snprintf` line (`%s [%s] %s`) via the sink — no `+=` concatenation. Standalone header-only probe passes (constexpr asserts, sink text, periodicity); monolith + full suite + tbody6 pass (only pre-existing memset warning).
* `2026-12-18 14:40 UTC` — note: `time_stopwatch` ctor `constexpr` removed (a stopwatch accumulates runtime clock readings, never a constant expression; only `time_string`/`make_time_string` formatting of a known integer is legitimately constexpr).
* `2026-12-18 14:45 UTC` — time_stopwatch manual control: added `start_time`/`running` + `start()`/`stop()` (stop folds interval into `clock`, bumps `counter`, no-op when not running; same accumulation as exiting time_scope). Probe extended (double-start/stop, accumulation, sink count) passes; monolith syntax unchanged.
* `2026-12-18 14:42 UTC` — time_stopwatch stop owns reporting: `stop()` folds any running interval (counter++), formats+logs, sets `stopped`; no-op once stopped. `start()` re-arms (clears `stopped`). Destructor only calls `stop()` when not already stopped — manual stop then destroy reports exactly once. Probe extended (idle stop, double stop, re-arm, destroy-after-stop) passes; monolith syntax unchanged.
* `2026-12-18 14:57 UTC` — fix: `time_log_message` was declared in `tachyon_time.h` but defined in fat `tachyon_library.cpp`, breaking header-only self-containment (link error for mini consumers). Now inline stdout sink in the header (`printf` only); fat definition deleted. Stopwatch reports no longer route through `g_logger` (accepted tradeoff of option 1). Verified: standalone probe prints `[Tachyon Profiler] [120 345 678 ns] [block] test`, two-TU link clean with no fat TU, full suite + tbody6 pass.
* `2026-12-18 15:14 UTC` — stop() zeros diagnosed/fixed: idle stop() (never started) reported `[0 0 0 ns]` and burned the one-shot report. Now `report()` is the print path; `stop()` folds+reports only when running (marks stopped); idle `stop()` is a silent no-op; destructor reports externally accumulated (time_scope) time when never stopped. Sleep probe: `[5 58 638 ns]` counter=1 correct. (Note: `/* CONSTRUCTOR */` comment spelling on ctor is pre-existing external edit.)
* `2026-12-18 15:20 UTC` — time_stopwatch autostart: constructor now starts timing by default; third arg `dont_autostart=false` opts out (idle for time_scope accumulation/manual start). Only in-tree construction is the TIME_SCOPED_ACCUMULATED macro's emplace_back(name, desc) — unaffected (autostarts, counter/clock accumulation unchanged). Probe (autostart fold-on-destroy, dont_autostart manual, explicit stop) passes.
* `2026-12-18 15:25 UTC` — rename: `dont_autostart` -> `autostart_no` (owner request). No call sites existed. Probe passes.
* `2026-12-18 15:30 UTC` — time_string += : added constexpr operator+= (char / const char* / time_string, truncating at capacity-1, null-safe); make_time_string rewritten to use += for '[', separators, suffix (numeric fields still via time_string_append_u64). Constexpr append probe (static_assert + runtime + truncation) passes.
* `2026-12-18 15:40 UTC` — tests: added `source/tests/ai_generated/time_stopwatch.cpp` (time_string construction/truncation/+=/constexpr append, make_time_string formatting, stopwatch autostart/autostart_no/manual stop/idle-stop/scope-accumulation/re-arm, time_periodic + now/elapsed). Wired into `unity_catch2_core.cpp` include list and BUILD `tachyon_library_test_headers`. Verified standalone (Catch macros stubbed, core header included): all checks pass, expected profiler lines printed.
* `2026-12-18 15:35 UTC` — R1-R4 time formatting: number conversion is now `time_string::append_number(value, width, pad)` member (free `number_to_time_string` + raw char*/i_write deleted); all loops already for-bounded (no while in header). Group semantics restored to original decomposition with proper padding: ms space-padded min-width 3 and unbounded (takes whole remainder), us/ns zero-padded to 3 (`[  0 000 000 ns]`, `[1234567 000 000 ns]`). AI test updated (group boundaries + append_number); standalone + spot probes pass.
* `2026-12-18 15:40 UTC` — comment: why digit buffer is 20 (max uint64 decimal digits).
* `2026-12-18 15:50 UTC` — tests: added slow `source/tests/ai_generated/time_long.cpp` (>1s path): synthetic exact cases (1'234'567'890 ns -> `[1234 567 890 ns]`, 1e9 ns -> `[1000 000 000 ns]`) + live 1.1s sleep stopwatch (`[1100 059 360 ns]` observed). Deliberately NOT included in unity_catch2_core.cpp (keeps default suite fast); listed in BUILD test headers. Verified standalone stub-run passes (~1.1s wall).
* `2026-12-18 15:45 UTC` — time_long unity+synthetic: `#include "ai_generated/time_long.cpp"` added to unity_catch2_core.cpp (was BUILD-listed but never included — hdrs listing does not compile fragments). Live 1.1s sleep case replaced with synthetic accumulated-clock case (1'234'567'890 ns folded directly, time_scope path); no sleeping anywhere. Verified: both time fragments stub-run in unity order, 0.00s wall, failures=0.
* `2026-12-18 15:50 UTC` — tests merged: `time_long.cpp` deleted (separate file was unnecessary). Its synthetic >1s cases folded into `time_stopwatch.cpp`: exact-boundary formatting (1e9 ns, 1'234'567'890 ns + asserts) in make_time_string section, accumulated-past-one-second section in lifecycle. Unity include + BUILD entry for time_long.cpp removed. Merged standalone run passes.
* `2026-12-18 16:00 UTC` — proper grouping: dropped the lazy ms/us/ns split (original hack). `append_number(value, width, pad, group)` inserts a separator every 3 digits from the right ('\0' disables; ',' or ' ' supported). `make_time_string` now prints the full ns digit string grouped: `[1,234,567,890 ns]`, `[120,345,678 ns]`, max-uint64 verified. AI test updated; standalone passes.
* `2026-12-18 16:05 UTC` — rename: `append_number` -> `append_grouped_number` (name now covers grouping job). Header + AI test updated; probes pass.
* `2026-12-18 16:10 UTC` — rename: `append_grouped_number` -> `append_format` (owner correction). Header + AI test updated; probes pass.
* `2026-12-18 16:15 UTC` — loops: emit loop converted to increment-only `i_reverse` form (no decrement anywhere in tachyon_time.h). Group boundary recomputed from the right: `(i_digit_count - i_reverse) % 3 == 1`. First attempt used emit-order %3 (broke 1000 -> `100,0`); caught by probe, fixed. Grouping + AI test pass.
* `2026-12-18 16:20 UTC` — sized strings: `time_string` now stores `size_` explicitly (no internal null scans). New sized ctor `(const char*, size)`; `std::string` copies by size (embedded nulls preserved). Null scans remain only at C-string input boundaries (literal ctor, `+= const char*`) plus the invariant terminator write. Embedded-null probe + AI test pass.
* `2026-12-18 16:25 UTC` — clamp bugfix: `append_format` pad loop overflowed `digits[20]` for width>20 (ASan stack-buffer-overflow at tachyon_time.h:335; `+= char` itself clamped correctly). Pad loop now bounded by buffer size. Regression cases added to AI test (width=100, 100x append clamp + terminator). ASan+UBSan probe clean.
* `2026-12-18 16:30 UTC` — append loops: range checks hoisted before loops (owner style). `+= const char*` measures length once, clamps copy count to room, copies directly; `+= time_string` clamps then copies (size advanced first; self-append reads trail writes, correct). No per-char `+= char` delegation. Note: `self += self.c_str()` now snapshots length (`abab`) instead of filling — correct call-time-value semantics. ASan+UBSan + AI test pass.
* `2026-12-18 16:35 UTC` — style: append loops use a single `i_write` cursor starting at `size_` (owner style); `size_` assigned from cursor after loop. Sanitizer + AI probes pass.
* `2026-12-18 16:38 UTC` — scaffold: thin command_property per plan (owned value + on_change, separate registry `array<command_property> properties`, uid primary/name alias, scalars+string types). Header: revised record (name/on_change), deleted `command_property_user` + `properties_`, `command.property` -> `uid property_id`. Impl: register (reject empty/bad-type/duplicate, auto-creates console command via internal append), get/set/by-name, set_text (parse-fail rejects preserving value), text. Console property branch rewired to single API path. Defaults + ENG debug_test_text migrated (c_log_debug_break overwrite fixed). Note: tachyon.command row/gate already existed externally. Probe (boot library->command, register/get/set/rejects/on_change/console) failures=0; syntax shows only pre-existing baseline errors.
* `2026-12-18 16:45 UTC` — dedupe: `command_property_find*` hand scans replaced with `entity_search_id_array`/`entity_search_name_array` (tachyon_entity.h:1269-1280; same helper console path already uses). Guards for uid{}/empty-name kept (array variants would match a default record). Probe failures=0.
* `2026-12-18 16:50 UTC` — dedupe values: property set path collapsed to one `command_property_assign(record, value)` (lookup -> type guard -> assign -> on_change); by-id/by-name/text all delegate. Parse/format/typed access stay on dynamic_primitive (from_string/to_string/get_*), not re-implemented. Probe failures=0.
* `2026-12-18 17:00 UTC` — single assign path: finished dynamic_primitive typed assignment (declared-but-undefined operator=(int) defined; added i64/f64/bool/char/byte — type implied on assign). Deleted property set_text/text/get_by_name/set_by_name; one `command_property_set(uid, dynamic_primitive)` remains (+ find_by_name returning record*). Console parses via from_string then sets. Probe (assign-implied types, rejects, console) failures=0.
* `2026-12-18 17:05 UTC` — dedupe: internal `command_property_assign` helper merged into the single public `command_property_set` (had exactly one caller after typed variants were deleted). Probe failures=0.
* `2026-12-18 17:10 UTC` — dedupe finds: both `command_property_find*` wrappers deleted; call sites use `entity_search_id/name_array` directly (uid{}/empty guards kept inline at get/set). Public find_by_name decl removed. Probe failures=0.
* `2026-12-18 17:15 UTC` — find wrappers restored as 1-line passthroughs over entity_search_*_array (owner request); call sites rewired to them. Note: passthrough returns .match (nullptr when absent), dropping the earlier uid{}/empty guards — safe because register rejects default records. Probe failures=0.
* `2026-12-18 17:20 UTC` — naming uniform: find wrappers renamed to entity convention `command_property_search_id_array` / `command_property_search_name_array` (search verb + array container, no by_name suffix). Both now public decls. Probe failures=0.
* `2026-12-18 17:30 UTC` — command_add rework: internal `command_add_internal` (entity_allocate_array append) shared by public add/register; public guard downgraded reject->warn (hand-built property supported, discouraged). Added `entity_allocate_array` (array counterpart of entity_allocate) in tachyon_entity.h; properties/command_list appends migrated off push_tail (queue/history push_tail kept). Probe failures=0 (manual hand-build now succeeds with warning).
* `2026-12-18 17:35 UTC` — entity_allocate_array parity: added `fstring name = ""` default arg + register-name-if-nonempty, mirroring entity_allocate. Probe failures=0.
* `2026-12-18 17:40 UTC` — traits dispatch (fmt analogue): `dynamic_traits<T>` specializations (tag/field/copy/destroy/format/parse) in tachyon_internals.h; copy_from/clean_old/from_string/to_string rewritten onto them; new `dynamic_visit(value, fn)` for type-agnostic consumers (one switch, generic lambda). Fixes tyon_string memcpy gap (now placement copy) and byte_ parse field. Plain get_* kept per owner. Traits probe + property probe failures=0.
* `2026-12-18 17:50 UTC` — correction: trait format()s were hardcoded per-type (relocated switches). Now delegate generically via fmt::format("{}", field) (picks up formatter<T>/format_as automatically). Added checked `dynamic_get<T>()` (tag must match trait tag else error monad) — visit alone cannot make stored type static. Plain get_* kept. Traits + property probes failures=0.
* `2026-12-18 18:20 UTC` — cleanup: dynamic_traits specializations rewritten in house style (multi-line bodies); redundant per-type `format` members deleted entirely — to_string formats fields directly via fmt (formatter<T>/format_as apply generically). Traits + property probes failures=0; only pre-existing baseline errors remain.
* `2026-12-18 18:25 UTC` — style: dynamic_traits members converted to PROC trailing-return form. `static` retained on trait members: required spelling to call Traits::op(...) without an instance (class-scoped, no this); at namespace scope static would mean internal linkage and is not used. Probes pass.
* `2026-12-18 18:45 UTC` — plan update: `plan_command_property.md` refreshed with scaffold status (executed 2026-12-18), owner flow statement (write -> update -> serialize -> thread synchronization -> functor report; GUI/property management motivating consumer; type meaning/consumer flow currently undefined), flow-coverage table (sync stage missing, GUI binding open), and resolved/open questions. No code change.
* `2026-12-18 18:35 UTC` — dispatch levels clarified: dynamic_get/dynamic_visit are compile-time dispatch (caller supplies T/fn); dynamic_visit now returns fresult (false on none/any instead of silent void). Added true runtime dispatch `dynamic_dispatch(self, e_dynamic_op, text, source)` (tag-keyed trait table: parse/copy/destroy/format-validity; no T at call site) for runtime-typed consumers (console/config/GUI). Traits + property probes failures=0.
* `2026-12-18 18:40 UTC` — rename: `dynamic_dispatch` -> `dynamic_visit_runtime` (owner naming; pairs with compile-time dynamic_visit). Probe failures=0.
* `2026-12-18 18:50 UTC` — clarification + non-templated visitor: dynamic_visit templated form is runtime dispatch on the tag (fn instantiated per type); added `dynamic_visitor` struct (plain per-type function pointers, void(T&) shape, null = unhandled/false) + non-templated `dynamic_visit(self, visitor)` overload in tachyon_library.cpp. Template constrained to exclude dynamic_visitor so overload resolution picks the plain form. dynamic_visit_runtime (op table) retained. Probes failures=0.
* `2026-12-18 19:05 UTC` — deleted: `dynamic_visit_runtime` + `e_dynamic_op` (owner call). Every op restated existing members (operator=/from_string/to_string/clean_old); dynamic_visit (templated + dynamic_visitor) is the runtime tag dispatch. Probes pass.
* `2026-12-18 19:10 UTC` — docs: usage comments added for both dynamic_visit forms (templated generic-lambda + dynamic_visitor function-pointer slots, with examples/failure semantics). dynamic_visit_runtime already deleted; verified no refs remain.
* `2026-12-18 19:15 UTC` — tests: added `source/tests/ai_generated/dynamic_visit.cpp` (templated visit dispatch/mutation/none, dynamic_visitor slots/unhandled/none, dynamic_get checked extraction, runtime-tag dispatch incl. unknown tag). Examples use named functors/functions, no lambdas (owner style). Wired into unity include + BUILD. Verified standalone (helpers hoisted, macros stubbed): failures=0.
* `2026-12-18 19:20 UTC` — comment cleanup: dynamic_visit usage docs rewritten short, no leading-asterisk docstring style (copy-friendly `//` lines), named-functor example instead of lambda. Comment-only.
* `2026-12-18 19:25 UTC` — comment fix: templated visit example now a plain templated function (`print_any<T&>` + `dynamic_visit(value, &print_any)`), not a functor struct with operator() (misleading invariant). Verified example compiles/runs.
* `2026-12-18 19:30 UTC` — comment correction: templated visit example must not show `&plain_template_fn` (cannot deduce T; proven compile error). Plain functions go through dynamic_visitor slots; generic ops need functor/lambda callable. Comment now states both honestly. Probe (plain slots + generic functor) passes.
* `2026-12-18 19:40 UTC` — visit interface redo: dynamic_visitor struct deleted (owner). dynamic_visit now takes generic callable `template <typename T> void fn(dynamic_primitive&)` (functor/lambda; visit fills T from tag — bare function-template names cannot deduce, proven). Callee receives whole primitive + T, accesses via dynamic_traits<T>::field. AI test rewritten (named functors, no lambdas/visitor). Probes pass.
* `2026-12-18 20:20 UTC` — visit contract: callee member renamed operator() -> invoke<T>(dynamic_primitive&); header example now shows wrapping a plain function into callable_wrapper{ invoke -> run<T> }. Test functors renamed. Probes pass.
* `2026-12-18 20:25 UTC` — comment fix: removed redundant run() layer from visit example; invoke() holds logic directly (forward to existing plain fn if present).
