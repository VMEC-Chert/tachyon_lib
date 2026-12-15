# Plans: subsystem dependency validation

Author: Muse Spark (meta/muse-ember)
Date: 2026-12-15

## Intent

Describe a named subsystem dependency graph and have the library prove the
graph is valid and return an initialization order. Construction is
deliberately out of scope — no DI container, no tick ordering (the header
note in `tachyon_entity.h` explicitly rejected dependency-tick ordering
for control-flow clarity).

## Current state

- Validator lives in `tachyon_entity.h` as `entity_validate_subsystems()`
  (draft), with `entity_subsystem_validation` / `entity_subsystem_node` /
  `entity_subsystem_layer` structs.
- Grounded in the existing shapes: `entity_subsystem { id; dependencies }`,
  `entity_context { names; subsystems }`, `g_entity`.

## Open items

1. Stabilize the draft API in `tachyon_entity.h`.
2. Horizontal per-layer print (test file today, library printer tomorrow).
3. ASCII/box graph render — format undecided.
4. Pre-init bootstrap: validator must run before `library_context_init`
   (`tachyon_library.cpp:876` sets `g_allocator`/`g_logger`). Ring:
   `array` depends on `g_allocator`. Candidate: zero-dep primitives
   header (`tachyon_primitive_containers.h` — fat pointers, static/bump
   pool, no STL).
5. `std::vector` rejected; bare `new`/stack/static pool preferred.

## Primitives scaffolding (barebones draft)

Stub headers created (no behavior implemented, declarations only):

- `source/tachyon_primitive_containers.h` — `primitive_allocator` (bump),
  `static_allocator<N>` (fixed pool), `primitive_array<T>` (fixed-capacity,
  `push_tail` returns false on full), `primitive_span<T>`. Namespaces
  `tyon::primitive`. Self-contained integer aliases; no STL/tachyon
  includes.
- `source/tachyon_primitive_math.h` — `integer_min/max/clamp/in_range`,
  `align_up`, `pointer_in_range`. Constexpr, no dependencies.

Rationale (mallchad): a safer, error-friendly `tyon::array` analog for
bootstrap code that cannot lean on `g_allocator` or logging. `std::vector`
rejected: (a) header-dependency order breaks (`include_tachyon_lib_core.h`
is order-sensitive), (b) exception/UB failure mode instead of named
errors. Heap smelly but not disqualifying; allocation count immaterial at
this scale.

Next steps: implement `primitive_allocator::allocate` (bump + align),
`primitive_array::push_tail` (grow from pool), then `static_allocator`
bridge to `i_allocator` if post-init handoff is wanted. Wire
`entity_validate_subsystems` to primitives only after scaffolding compiles.
