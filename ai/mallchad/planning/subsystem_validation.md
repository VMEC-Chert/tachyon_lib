# Plans: subsystem dependency validation

Author: Muse Spark (meta/muse-ember)
Date: 2026-12-15
Revised: 2026-12-16 (single-input dedup, writer table, real-order
inventory, holder semantics, failure-behavior decision).

## Intent

Describe a named subsystem dependency graph and have the library prove the
graph is valid and return an initialization order. Construction is
deliberately out of scope — no DI container, no tick ordering (the header
note in `tachyon_entity.h` explicitly rejected dependency-tick ordering
for control-flow clarity).

**Deduplication is a hard requirement, not polish.** The subsystem
dependency graph has exactly one input, one table, one validator, and
one output. Today there are two inputs (the fat `entity_subsystem`
list and the primitive record table), two validators, and two output
types. End state after this plan: one list, one table, one validator,
one output. The other half is deleted, not bridged. Wherever this
plan says "source" and "mirror," read "the one table" and "views into
it." Anything that needs a parallel copy is a bug, not a design.

The subsystem list is the single source of truth for boot order. A
pre-init validator must prove the graph acyclic, every dependency name
resolves, no node depends on itself, and no two rows share a name, then
emit `initialization_order` (flattened layers) and
`initialization_layers` (horizontal per-layer groups for printing).
This runs before `library_context_init` (`tachyon_library.cpp:876`),
where `g_allocator`/`g_logger` are set (895/898) and the ring
(`array` depends on `g_allocator`) would be unresolvable. Anything that
needs `array<fstring>`, `push_tail` on fat arrays, `TYON_ERRORF`, or
`entity_context` is therefore disqualified from the pre-init path.

## Current state

### Validators (both Kahn, 2026-12-15 22:52 UTC)

- `tachyon_entity.h` — `entity_validate_subsystems()` (fat,
  `array`/`fstring`, reads `g_entity`). Marked delete-pending,
  test-only caller (AI test). Its registry underneath is real.
- `tachyon_primitive_subsystems.h` — `primitive_validate_subsystems()`
  (primitive-only, `cstring` records, `primitive_array` storage,
  duplicates now reported — the fat draft silently took first match).

Both implement Kahn's algorithm: nodes with indegree zero initialize
next; each round of zero-indegree nodes is one initialization layer;
flattening layers yields a valid order; nodes left with indegree > 0
after the peel imply a cycle. Names are resolved to indices once during
graph construction; the walk itself is pure indices. Edge direction:
dependency -> subsystem (an edge `a -> b` means `b` waits on `a`, and
`a` appears earlier in the order).

### Containers + subsystems are header-only

No TU needed for primitives. Fat `tachyon_entity.h` was restored to its
original shape (primitive variant lives only in its own header).
`BUILD.bazel` `tachyon_library_headers` `hdrs` includes
`source/tachyon_primitive_containers.h` and
`source/tachyon_primitive_subsystems.h`.

### `g_entity` is live — three contexts, do not conflate

`g_entity` / `entity_context` (`tachyon_entity.h:71-78`, defined `new`
in `tachyon_entity.cpp:4`) is **live for entity names, not subsystem
names**: `g_entity->names`
(`std::unordered_map<uid, fstring>`) is the post-init name registry
written by every `entity_register_name` caller (`platform_sdl.cpp:149,
532`, `platform_vulkan.cpp:326,369,1016,1388,2269`,
`tachyon_render.cpp:194`, `tachyon_ui.cpp:443`) and read by
`entity_lookup_name`/`entity_lookup_id_by_name`
(`tachyon_entity.h:156-180`) plus the `g_entity->names` debug print at
`tachyon_ui.cpp:132` (`entity_print_names`). Those registrations are
*entity* names — fonts, widgets, render targets, image handles (see
`platform_sdl.cpp:149` registering a file/font entity; `tachyon_ui.cpp:
443` registering widget names) — **not** subsystem names. There is no
engine code anywhere that registers a subsystem name or a subsystem
dependency relationship; `g_entity->subsystems` is populated only by
the AI test. Do not conflate a loaded widget name with a subsystem
dependency name.

Three similarly-named contexts, twisted apart:

1. `g_entity` / `entity_context` — entity-name registry + the draft
   subsystem list (`tachyon_entity.h:71-78`). The `names` half is live
   post-init; the `subsystems` half (only populated by the AI test via
   `entity_register_subsystem`, `tachyon_entity.h:125-140`) is the
   draft input this plan deletes.
2. `g_entity_type<T>` / `entity_type_definition` — per-type entity
   storage, exercised in `tachyon_lib_tests_core.cpp:139-143` with
   `entity_allocate<file>` + `file_load_binary` (a different store —
   typed entities, not subsystems).
3. `entity_list<T>` (`tachyon_entity.h:117-122`) — the per-type
   `array<T>` list behind `entity_allocate`/`entity_tick_all`/
   `entity_search_id`/`entity_search_name` (`tachyon_entity.h:379-
   444`). Engine hot path (`g_ui->widgets`, `g_library->files`,
   `g_vulkan->render_targets`).

Only `g_entity->subsystems` + the fat validator algorithm are
test-only draft. The primitive subsystem validator competes with (1)'s
`subsystems` half only — it must not touch (2)/(3), and after dedup it
replaces the `subsystems` half entirely.

### What the fat validator does (to be deleted, including its input)

`entity_validate_subsystems()` (`tachyon_entity.h:242-370`) derives its
graph from `g_entity->subsystems` (typed `entity_subsystem` rows with
`entity_uid` ids + name lookups via `entity_lookup_name`), copies names
into owned `fstring` nodes (`entity_subsystem_node`,
`tachyon_entity.h:219-230`), resolves dependency names by linear scan
(first match wins — duplicates silently ignored), records
`unknown_subsystem`/`self_dependency`/leftover `cycle` into
`entity_subsystem_error` lists both per-node and flat
(`entity_subsystem_validation`, 234-241), and peels layers into
`entity_subsystem_layer` groups (`i_subsystems` + `subsystem_names`).
Its only caller is the AI test; the dependency spec it validates
(`g_thread -> g_library`, `g_library -> allocators -> math`, etc., in
`entity_subsystem_order.cpp`) is invented from memory and unvalidated
against the real init order. The fat algorithm carries no pool-
exhaustion story — it cannot fail for storage reasons, which is fine
for it but is exactly why it cannot serve pre-init.

The fat *input* is four items, all deleted (not bridged):

1. `entity_subsystem` (`tachyon_entity.h:63-68`) — `entity_uid<t_self>
   id` + `array<entity_uid<t_self>> dependencies`.
2. `entity_context.subsystems`
   (`tachyon_entity.h:74`) — the `array<entity_subsystem>` member.
3. `entity_register_subsystem`
   (`tachyon_entity.h:125-140`) — mints `uid{uuid_generate()}` per
   registration and appends to `g_entity->subsystems`.
4. `entity_validate_subsystems` (+ its node/layer/validation/error
   structs, `tachyon_entity.h:197-241`).

Result: exactly one subsystem input remains
(`primitive_subsystem_record[]` in the `g_subsystem()` table, one
validator, one output). `entity_context.names` and
`entity_register_name`/`entity_lookup_*` are untouched (they serve
entity names, context 1's live half, and the widget/font lookups).

### What the primitive validator does (the keeper)

`primitive_validate_subsystems(pool, systems)` reads a borrowed
`primitive_span<primitive_subsystem_record>` (`cstring name` +
`primitive_span<cstring> dependencies`) and writes into a caller-owned
`primitive_allocator` pool: `primitive_subsystem_node`
(`name`, `primitive_array<i64> dependents`, `indegree`),
`primitive_subsystem_layer` (`primitive_array<i64> i_subsystems`),
`primitive_subsystem_validation`
(`nodes`, `validation_errors`, `initialization_order`,
`initialization_layers`) — all in
`tachyon_primitive_subsystems.h:15-67`. Errors are
`e_primitive_subsystem_error_kind`
(`none/any/unknown_subsystem/self_dependency/cycle/`
**`duplicate_subsystem`**/**`storage_exhausted`**,
lines 15-31) emitted through `primitive_push_error` (lines 69-89);
name compare is exact `cstring` (`primitive_name_match`, 91-112, with
`TYON_PRIMITIVE_POSIT_*` null preconditions). Duplicate handling:
first occurrence wins the node slot, later rows error and are skipped
(in-degree/layer calculations run over unique nodes, so indices into
`nodes` ≠ input rows — the validator re-maps rows to nodes explicitly).
Pool exhaustion is fatal and reported (`storage_exhausted` + early
return) rather than corrupting the order. Probe coverage
(`/tmp/opencode/primitive_validate_check.cpp`): valid DAG (12 nodes,
6 layers — layer count confirmed against the fat test's expectation),
cycle, unknown, self, duplicate, tiny-pool exhaustion — all pass
(3712/64 KiB used for the DAG).

### What the containers provide

`tachyon_primitive_containers.h` (lines 1-246, one dependency
` tachyon_code_helpers.h`, `<cstddef>`/`<new>` only): `primitive_allocator`
(bump + align in `allocate`, `TYON_PRIMITIVE_POSIT_*` traps on contract
violations — null base, negative `used`/`capacity`/`bytes`, non-positive
alignment; exhaustion for legal requests is the only soft `nullptr`
path), `static_allocator<N>` (`alignas(16)` pool, constructor presets
`base`/`capacity`/`used` = 0), `primitive_array<T>` (grow-by-doubling
from the pool in `push_tail` with cardinality/size overflow guards,
`push_tail_unbounded` for caller-reserved storage, bounds-checked
`operator[]`, `swap`/copy/move assignment), `primitive_span<T>`
(borrowed, bounds-checked). Probe
`/tmp/opencode/primitive_containers_check.cpp` covers bump+align,
exhaustion, reset, growth/copy, unbounded, span, empty/exhaustion —
all ok; bump leak-on-grow is an accepted tradeoff (`reset()` reclaims).

## Plan: `g_subsystem` static + lazy load (2026-12-15 23:54 UTC, expanded 2026-12-16 00:09 UTC, single-input dedup added 2026-12-16)

Pre-init home for the primitive validator, leaving `g_entity`'s
*entity-name* registry untouched. The validator's contract has always
been "reads a borrowed span + caller pool" — this plan supplies the
process-lifetime borrower and pool it was missing. Without this, the
primitive validator is a library with no data: correct Kahn over
nothing.

### Deduplication: one input, one table, one validator

End state, stated once and enforced:

**There is exactly one subsystem dependency graph in the process.**
It is `primitive_subsystem_record[]` in the `g_subsystem()` holder.
There is no `entity_subsystem` list, no second name table for
subsystems anywhere, and no adapter copying between two live lists.

Deleted on landing: the four fat-input items listed above
(`entity_subsystem`, `entity_context.subsystems`,
`entity_register_subsystem`, `entity_validate_subsystems` + its
structs). Migration, not coexistence:

| Old (deleted) | Replaced by |
|---|---|
| `entity_subsystem` row | `primitive_subsystem_record` row in the one table |
| `entity_register_subsystem(uid generate + append)` | one-time table fill from baked rows (uid loaded from file, not minted) |
| `entity_validate_subsystems` (fat Kahn) | `primitive_validate_subsystems` (primitive Kahn — the keeper) |
| `entity_subsystem_validation` output | `primitive_subsystem_validation` output |

`entity_context.names` / `entity_register_name` /
`entity_lookup_name` / `entity_lookup_id_by_name` are **not deleted** —
they serve entity names (fonts/widgets/targets), a different
namespace. No subsystem input goes through them after dedup; subsystem
lookups go through `g_subsystem()`.

### Who writes what (post-dedup)

| Path | Writes | Reads |
|---|---|---|
| `g_subsystem()` (static) | the one record table (filled once, then read-only) + validation output (in the same pool) | nothing post-fill (validation output is append-only) |
| `primitive_validate_subsystems` | output arrays in the caller's pool | one table only |
| `entity_register_name` | `g_entity->names` (entity names) | `std_unordered_map_key_exists` on `g_entity->names` |
| `entity_lookup_name` / `entity_lookup_id_by_name` | nothing (read-only) | `g_entity->names` (+ static-table fallback) |
| Post-init init-walker (future) | consumes `initialization_order` | `initialization_layers` |

Nothing else writes a subsystem input. `g_entity->subsystems` never
exists again, so there is no second writer to arbitrate.

### Motivation

1. **No storage = unfinished feature.** The primitive validator ships
   with no table, no global, no initializer. Nobody anywhere creates a
   full `primitive_subsystem_record[]`. The pre-init path needs a
   blessed, process-lifetime holder for records + pool so boot code can
   call `primitive_validate_subsystems` without first fabricating a
   registry.
2. **The pre-init gap is structural, not stylistic.** `array<fstring>`
   needs `g_allocator`; `push_tail` on fat arrays allocates via it;
   `TYON_ERRORF` needs the logger; `std::unordered_map` pulls STL into
   the header order. A pre-init holder must be built from
   `static_allocator` + `primitive_array` + `cstring` only. The same
   primitive-only restriction is why the containers are header-only
   with no TU.
3. **`uid` cross-run introspection (R3) needs a home that survives
   init.** `uid` (`tachyon_library.h:1688`, with `u128` at 1557) pairs a
   stable `i64` with a bakeable `u128` uuid. It must be baked to a
   file and loaded back — raw `i64` loses the audit trail, and runtime
   `uuid_generate()` per registration (`entity_register_subsystem`,
   `tachyon_entity.h:136`) creates names that differ per run. The
   baked table is what the primitive records borrow names from.
4. **`g_entity` is post-init only (module-level `new` at static-init).**
   Even though it is defined (`new entity_context{}`), nothing
   initializes it with real subsystems — no call ever populates
   `g_entity->subsystems` in the engine; the test fabricates
   subsystems itself and validates them with the fat validator. (The
   `names` map *is* populated live, by every `entity_register_name`
   caller — render targets, fonts, widgets — but those names are
   entity names, not subsystem names; see "Three contexts" above.
   Do not conflate a loaded widget name with a subsystem dependency
   name.) A pre-init subsystem list must be storable without
   depending on a `entity_context` that only exists post-init.

### Design: the static holder


> **Update (2026-12-16):** `g_subsystem()` converted to `extern subsystem_context g_subsystem;`
> declared in `tachyon_entity.h`, defined in `tachyon_entity.cpp` (was Bare function-local static).
> Owner directed `extern` over first-call construction; dynamic initialization across TUs is
> unordered, so a static-init-time `g_subsystem_add` may touch it before its constructor runs
> (`pool.size_reserved` zero-init = 0, not `64 * 1024`).

Add to `tachyon_primitive_subsystems.h` (or a short TU when a home is
chosen — see Open Questions):

```cpp
// Naming: g_subsystem() matches the g_* family (g_entity, g_allocator,
// g_logger, g_command) while being honest that it is a lazy accessor,
// not a pointer global. The out-name "g_subsystem" is used deliberately
// (not "g_subsystems" plural-of-table): it is the subsystem context.
POST-INIT CONTEXT vs PRE-INIT CONTEXT
  g_entity          : post-init, pointer to entity_context*
  g_allocator/g_logger : post-init, set by library_context_init
  g_subsystem()     : pre-init, function-local static value
```

* **Function-local static accessor** (first-call construction), modeled
  after `thread_local g_allocator` (`tachyon_library.cpp:16`): the
  holder object is constructed on first access, never at static-init
  time (avoiding init-order fiasco with TU-local statics) and never
  before `library_context_init` if nobody calls it. It is the one
  `g_*` that is a **value, not a pointer** — pre-init data can't be
  filled by `library_context_init` (`g_allocator`/`g_logger` set at
  895/898), so it must exist before the first subsystem registers.
  `new` + heap pointer buys nothing pre-init (heap is what the pool
  avoids, and a pointer would need the same heap anyway).
* **What the static owns:**
  * A `static_allocator<N>` pool (poolid triplet: `base`,
    `capacity`, `used`). `N` is the single tunable: sized for the
    current subsystem table + `primitive_array` doubling headroom
    (64 KiB covered the 12-node DAG in 3.7 KiB; pick a generous N or
    size from the baked table — open question below).
  * The `primitive_subsystem_record[]` **table** itself: name
    `cstring` + dependency `cstring` spans. Strings are literals or
    baked-file storage; records borrow, they never own. The table is
    filled once at registration/bake-load and read-only after —
    validation never mutates it.
  * (When it lands) the `primitive_subsystem_validation` output
    lands in the same pool — no second pool, no copy-out.

`g_subsystem()` returns a reference; name it after the `g_` convention
(`g_allocator`, `g_logger`, `g_entity`, `g_command`,
`g_thread_subsystem`, `g_linux`) rather than an obscure noun — the
prefix tells a reader "global-ish, read the definition for the
lifetime story."

### Construction, thread-safety, and test-reset semantics

The holder is a function-local static behind a single accessor. That
answers the three questions the reader will immediately ask:

* **Single construction.** The accessor is the only constructor. In
  C++11 and later, a function-local static is initialized exactly once
  even when reached from multiple threads (the standard's
  thread-safe function-local statics guarantee covers `inline`
  functions, so every TU sees the same object). First caller to
  `g_subsystem()` constructs; later callers reuse. No TU-local second
  copy, no `new`, no init-order fiasco (nothing is touched before
  first use).
* **Thread-safety.** The table itself is append-only fill-once then
  read-only: fill-then-freeze. Construction is thread-safe by the
  standard; concurrent *fills* are not — fill happens at program
  startup on one thread (registration/bake-load, before any worker
  thread exists; `g_thread` gets a `thread_context*` from
  `library_context_init` long after). After fill, reads (validation,
  lookups, init walk) are mutually safe and need no locks — the same
  assumption `g_entity->names` already makes for its readers. If a
  future global-registration pattern violates fill-then-freeze
  (e.g. subsystem appears off a worker thread), fill moves behind a
  caller-provided mutex — explicitly out of scope now, documented
  here so it isn't discovered later.
* **Test reset.** The static persists across tests in one binary
  (unity build). Tests that fill the table must reset it: provide
  `g_subsystem_reset()` (clears table count + pool `reset()`), and
  every test that fills the table calls it in arrange/assert
  teardown — or the test fixture's global is declared in the test
  and built there instead of at process scope. Whichever is chosen,
  it is decided now: **one accessor, one reset entry point, no
  test that bypasses it.** The AI test today builds its own arrays
  and never touches a global — after dedup it must use the holder
  (or the fixture-local equivalent) and reset; that isolation story
  is part of the build, not an afterthought.

Since the holder lives in a header (`inline` function), the C++17+
inline-static guarantee is load-bearing: one object program-wide.
The file is `#pragma once` and the function is `inline`, so the
aliasing pitfall ("who bound the static at static-init time?") is
bounded by "nobody — first call wins." If the build moves to a `.cpp`
home (open question 1), the same single-construction guarantee comes
from the TU-local static there.

### Data flow

```
Bake / register (static init or explicit one-time load)
  records[] <- name literals + dep literals (+ uid in bake file)
        |
        v
g_subsystem() constructed on first call (static storage, 0 pools)
        |
        v
primitive_validate_subsystems(pool, span(records))
        |  (writes nodes/errors/order/layers into the same pool)
        v
is_valid == false  -> hardcoded trap (see Failure Behavior below)
is_valid == true   -> boot in layer order: for each layer, init each
                        subsystem in initialization_order
        |
        v  (lazy materialization, post-init readers)
entity_lookup_name / entity_lookup_id_by_name:
  miss in g_entity->names/cached map  ->  ask g_subsystem() table
  (name lookup falls back to the pre-init table; nothing is
   *written* into g_entity today — see open question)
```

### Real init-order inventory (what the table must contain)

The validator's whole claim is "we prove the real boot order is
valid." Today the only dependency spec in the tree is invented
(`entity_subsystem_order.cpp`: `math -> allocators -> g_library ->
{thread, logger} -> {entity, linux, container} -> {assets, vulkan}`).
Nothing else in the codebase lists a subsystem's deps. Item 6
("replace the invented spec") therefore has to resolve three
sub-questions before a single mapping is written:

1. **Who emits the rows?** Two candidate generators, pick one:
   (a) *self-registration*: each subsystem's `*_init` declares its
   deps once (a `g_subsystem_add(name, deps[])` at file scope); the
   table is built at first `g_subsystem()` call. (b) *bake list*: a
   generated `.inc` of literal rows emitted alongside the `uid` bake
   step; the table is filled by a one-time load. Self-registration is
   MAINTENANCE-CLEAN but ordering-sensitive (init order of TUs);
   bake list is ORDER-DETERMINISTIC but needs a gen step. Pick and
   document; do not run both.
2. **Who consumes `initialization_order`?** Today, nobody (only the
   test prints it). The plan's "Boot in layer order" needs a real
   consumer: either `library_context_init` walks the layers (and
   `platform_init` at `tachyon_library.cpp:916` /
   `asset_machinery_init` at 919 become *layer-driven* instead of
   hardcoded calls), or subsystem init stays explicit call order and
   validation is a test-only gate ("does what we just registered
   make sense"). Choose one; the other choice leaves the validator
   ornamental.
3. **Out-of-scope: the names in `g_entity->names`.** The real order
   statement covers subsystem rows only. Entity/widget/font names in
   `g_entity->names` are not subsystems and never enter the table
   (they are post-init dynamic data; the table is pre-init static).

### Failure behavior: hard trap at boot, errors for tests only

**Decision:** a failed validation at boot is a hard trap
(`TYON_PRIMITIVE_POSIT_GOOD` / `TYON_BREAK`), the same failure mode as
`library_context_init`'s double-init path (`tachyon_library.cpp:885`:
`fmt::print` then `TYON_BREAK()`). Consequences, stated plainly:

* A graph typo (unknown dep, self-dep, cycle, duplicate) or pool
  exhaustion **traps the process** at boot. No logger is available to
  print a friendly message — the logger doesn't exist pre-init by
  design, and `TYON_PRIMITIVE_POSIT_*` is `__builtin_trap()` while
  `validation_errors` are tokens, not strings. The trap is the failure
  mode; debugging is via the debugger.
* The *clean* reporting path (`validation_errors` naming the
  subsystem + dep + kind) is therefore **for tests**, where the
  caller can read the pool after `primitive_validate_subsystems`
  returns. The existing probe (`primitive_validate_check.cpp` —
  cycle/unknown/self/duplicate/exhaustion) already reads that path.
* There is no soft/logged failure on the pre-init path. If printing
  matters later, validation must run *after* the logger exists (split
  pre-init hard-trap validation vs post-init reporting) — that split
  is deliberately not built here; if it becomes needed, the plan
  gains a "post-init reporter" step, not a second validator.

### Lazy load into `g_entity`

`entity_register_name` / `entity_lookup_*` keep working unchanged.
Subsystems *read* `g_entity->names` for name lookup but never write
subsystem rows into it. Lazy load covers subsystem names only: code
that asks "what is the `uid` for this subsystem name / the name for
this subsystem `uid`" (`entity_lookup_name`,
`entity_lookup_id_by_name`, and — if they ever query by subsystem
name — the `g_entity->names` iterate in `tachyon_ui.cpp:132`, the
`entity_print_names` debug print, and the future library-printer path)
falls back to the `g_subsystem()` table on a miss in
`g_entity->names`. Two shapes (open question 4):

* **Write-through (eager materialization):** on first fallback hit,
  insert the `uid -> name` pair into `g_entity->names` so subsequent
  lookups hit the fast map. One write path, dict stays warm.
* **Read-through (no write):** a fallback lookup walks the static table
  on every miss. Zero cache invalidation, but each miss is a linear
  table scan.

Either way `g_entity->names` stays a cache of entity names, never a
second subsystem source. The materialization path never creates a
second subsystem list — "materializing" a subsystem pair into
`g_entity->names` does not license storing a dependency list anywhere
but the one table.

### Deletion plan (the fat validator + the fat input)

Once `g_subsystem()` + primitive validation cover pre-init:

1. **Delete fat input:** `entity_subsystem`
   (`tachyon_entity.h:63-68`), `entity_context.subsystems`
   (`tachyon_entity.h:74`), `entity_register_subsystem`
   (`tachyon_entity.h:125-140`, including its per-registration
   `uid{uuid_generate()}` at line 136 — the bake loads `uid` instead).
   `g_entity`/`entity_context` itself stays (the `names` registry is
   live; the struct just loses the `subsystems` member).
2. **Delete fat algorithm:** `entity_validate_subsystems()` +
   `entity_subsystem_node`/`entity_subsystem_layer`/
   `entity_subsystem_validation`/`entity_subsystem_error` +
   `e_entity_subsystem_error_kind` (`tachyon_entity.h:197-241`,
   `242-370`). The per-node `errors` list either migrates its
   attribution to the primitive validator's
   `primitive_subsystem_error` sink (which already exists,
   `tachyon_primitive_subsystems.h:69-89`) or is dropped — dropping
   is the cheaper correct choice because the flat
   `validation_errors` list already names the subsystem index.
   Either way it is decided at deletion time, not left as a dangling
   conditional.
3. **Re-point the AI test** (`entity_subsystem_order.cpp`) at
   `primitive_validate_subsystems` + the `g_subsystem` table; it
   already builds its `order_spec`/`deps_spec` as `array<fstring>` —
   it rewrites those into `primitive_subsystem_record` rows and calls
   the one validator. The existing invented spec stays as the first
   test snapshot; the real-total-order replacement is item 6 below.
4. **Output renames preserved:** `initialization_order` (flat) /
   `initialization_layers` (horizontal groups, test-compat).

### Decisions on the six open points (your answers)

Recorded verbatim from review: #1 = `entity.h`, #2/#3/#5 = accepted,
#4 = premature optimization (read-through), #6 = per-subsystem
self-serve validation.

1. **Where does `g_subsystem()` live?** — In **`tachyon_entity.h`**,
   as `extern` next to `g_entity` (`tachyon_entity.h:78`). No new
   files. The subsystem context is a simplified derivative of the
   entity context — it lives in `entity.h`, inside the one header
   users already include for this. A "bundle of files laying around"
   is exactly what it replaces. The `.cpp` backing is
   `tachyon_entity.cpp` (its sole `g_entity = new ...` definition is
   already there, line 4) — the accessor's function-local static and
   pool live next to `g_entity`'s definition. `tachyon_primitive_*.h`
   stays fat-dep-free (no new include of entity.h; the extern is
   fat-side only, primitives stay ignorant).
2. **Pool size `N`.** — Configurable (your "k"): `static_allocator<N>`
   takes `N` as its template parameter; the holder picks a fixed
   generous value (64 KiB — 17× headroom over today's 3.7 KiB DAG).
   Tuning knob, not a question.
3. **Table shape.** — Accepted (your "k"): the table records each
   subsystem's dependencies — `name` row first, then the names it
   depends on. Names-only cannot prove order, so deps carry.
   `uid` rides along for the cross-run audit trail.
4. **Fallback lookup for `g_entity->names`.** — Read-through
   (your answer): on a `g_entity->names` miss, scan the subsystem
   table every time, no write. Premature optimization to do more —
   only matters on extremely small CPUs (< 200 Hz class, L1-cache
   scale), and the subsystem table is nova-tiny (dozens of rows,
   fits in a cache line). Write-through's hidden mutation during a
   const-looking read is declined.
5. **Row generator.** — Self-registration (your "k"), each module
   self-contained: a file-scope `g_subsystem_add("vulkan",
   {"linux","sdl"})` (or equivalent) next to the module's own code;
   adding a subsystem means adding its row where its code lives.
   Works when the library is a subdependency — downstream repos
   register subsystems with zero changes here and mutual deps resolve
   through the one table. Bake-list (central generator) dies.
6. **What consumes `initialization_order`.** — **Per-subsystem
   self-serve on init (pre-init validation).** Each subsystem, at its
   own init point (before `library_context_init` if possible,
   otherwise inside `platform_init`/`asset_machinery_init` before
   the subsystem's own first use), asks the one table: "validate my
   subtree: my name, my deps, are my deps initialized before me per
   the layers?" The validator is not one gating call at the end of
   `library_context_init`, and not a silent assert. Every subsystem
   gets to detect its *own* misordering before it poisons code
   downstream, and fix its own deps list at its own declaration
   site. Layer walk is distributed: the ordering is proven per-
   subsystem at the moment each subsystem cares, using

   * `initialization_layers` — position in the layer list tells a
     subsystem everything that must be initialized before it,
   * `initialization_order` — the flat flatten order, for subsystems
     that only need "am I before X."

   `library_context_init` does not drive the boot from the layers;
   each subsystem self-serves the proof from the one table.

## Open items (remaining)

1. Stabilize the draft API in `tachyon_entity.h`.
2. Horizontal per-layer print (test file today, library printer tomorrow).
3. ASCII/box graph render — format undecided.
4. Pre-init bootstrap: `primitive_validate_subsystems` already runs
   before `library_context_init` (`tachyon_library.cpp:876` sets
   `g_allocator`/`g_logger`). Ring: `array` depends on `g_allocator`;
   the primitive header has no `array`/`std::vector`.
5. `std::vector` rejected; bare `new`/stack/static pool preferred.
6. Replace the invented dependency spec in
   `entity_subsystem_order.cpp` with the real validated init order.
   Comes with the per-subsystem inventory that follows the
   self-serve design (each module declares its deps at its own
   init site; layer/order consumption is per-subsystem).
7. `entity_print_validation()` (library printer, R3) — currently the
   test prints `layer {}: {}` lines itself.

## Primitives (implemented 2026-12-15 22:48 UTC, subsystems 22:52 UTC)

- `source/tachyon_primitive_containers.h` — header-only, one dependency
  (`tachyon_code_helpers.h`; `<cstddef>`/`<new>` only), namespace `tyon`:
  `primitive_allocator` (bump + align; nullptr on exhaustion;
  `TYON_PRIMITIVE_POSIT_*` traps on contract violations like null base,
  negative bytes, non-positive alignment), `static_allocator<N>` (fixed
  pool, `alignas(16)`, constructor presets base/capacity/used),
  `primitive_array<T>` (grow doubles from pool on `push_tail`, false on
  exhaustion with old storage intact; `push_tail_unbounded` for
  caller-reserved storage; bounds-checked `operator[]`), `primitive_span<T>`
  (borrowed, bounds-checked). Probe
  `/tmp/opencode/primitive_containers_check.cpp` covers bump+align,
  exhaustion, reset, growth/copy, unbounded, span, empty/exhaustion —
  all ok; bump leak-on-grow is an accepted tradeoff (reset reclaims).
- `source/tachyon_primitive_math.h` — `integer_min/max/clamp/in_range`,
  `align_up`, `pointer_in_range`. Constexpr, no dependencies (trig
  inline-evidence 22:40).
- `source/tachyon_primitive_subsystems.h` — `e_primitive_subsystem_error_kind`
  (adds `duplicate_subsystem` + `storage_exhausted`),
  `primitive_subsystem_record/node/layer/validation`,
  `primitive_name_match` (exact), `primitive_push_error` (sink),
  `primitive_validate_subsystems` (Kahn over `primitive_span` records,
  unknown/self/cycle/duplicate + exhaustion). Probe
  `/tmp/opencode/primitive_validate_check.cpp` — valid DAG (12 nodes,
  6 layers), cycle, unknown, self, duplicate, pool exhaustion — all ok
  (3712/64 KiB used for the DAG).

Rationale (mallchad): a safer, error-friendly `tyon::array` analog for
bootstrap code that cannot lean on `g_allocator` or logging. `std::vector`
rejected: (a) header-dependency order breaks (`include_tachyon_lib_core.h`
is order-sensitive), (b) exception/UB failure mode instead of named
errors. Heap smelly but not disqualifying; allocation count immaterial at
this scale.

Implemented (2026-12-15 22:48–22:52 UTC): `primitive_allocator::allocate`
(bump + align), `primitive_array::push_tail` (grow from pool),
`primitive_validate_subsystems` (Kahn). Remaining: `g_subsystem` static
holder + lazy `g_entity` materialization (see Plan above), then delete
the fat validator + fat input and re-point the AI test.

## Plan: single-path `primitive_array` allocation (2026-12-16, owner-directed)

Owner finding: `primitive_array::change_allocation` is "really dodgy,
multiple redundant paths for the same features." Fix directive: mirror
the original `tyon::array`'s one dynamic allocator path; the dynamic
(`i_allocator*`) path is all that is needed. A templated allocator path
is unnecessary.

### Redundancy inventory (verified by reading + grep, 2026-12-16)

All in `source/tachyon_primitive_containers.h` (primitive_array) and
`source/tachyon_containers.h` (fat array):

1. **Dead `old_allocator` parameter.** `change_allocation_impl(new,
   old, count)` (`tachyon_primitive_containers.h:478`) receives two
   allocator pointers but the zero branch (`:482-491`) ignores `old`
   entirely — it calls `cleanup()`, which reads the still-recorded
   `allocator_`. Two parameters exist to serve one branch (grow, :531);
   the other branch silently uses a third source of truth.
2. **Same-reservation fast path is a latent wrong-backend free.**
   `:492-497`: when `count == size_reserved`, the impl overwrites
   `allocator_` and returns true *without moving the block*. The data
   still lives in the old backend's block, but the recorded allocator
   now names the new backend. A later `cleanup()`/grow frees the old
   block through the new backend. The counting-allocator probe
   (`primitive_change_allocation_check.cpp:118`) exercises only the
   same-allocator case, which is the harmless sub-case; the
   cross-backend same-size rehome is untested and wrong. This is the
   same bug class fixed in the earlier audit (now on the grow path).
3. **Grow duplicates `cleanup()`.** `:519-534` re-implements
   destroy-active-range + scrub-reserved + deallocate-through-producer
   inline, gated by `autofree` a second time. `cleanup()` (`:434-455`)
   does exactly this and is not reused — two copies of the owned-block
   release protocol that can drift.
4. **Dead helpers, zero callers** (grep-verified across the whole
   vmec tree; `.allocate(` hits are all third-party tbb/opencl):
   * `primitive_array::destroy_active_range()` (`:459-467`) — no
     callers in-tree or in probes.
   * fat `array::change_allocation_raw(count)` (`tachyon_containers.h:456`)
     — no callers.
   * fat `array::allocate(allocator, count)` (`tachyon_containers.h:478`,
     self-marked `// TODO: BROKEN`) — no callers; also buggy (assigns
     `raw_pointer` result to `pointer<T>`, no destroy of old block).
5. **Repeated release ritual.** three sites in `tachyon_entity.h`
   (`:549-552` in `g_subsystem_add`, `:587-590` in `subsystem_validate`,
   `:680-683` in `g_subsystem_reset`) spell out
   `change_allocation(&pool, 0)` ×4 + `pool.reset()` verbatim. Each
   could be one `release()` call on `primitive_array` — and, once
   `change_allocation(count)` exists, `release()` is exactly
   `change_allocation(0)`, so no new public name is needed; the
   holder just needs a private `release_validation()` helper to stop
   the triple duplication.

### Design: the one path (fat `tyon::array` shape)

Fat `array` (`tachyon_containers.h:397-453`) has exactly two public
overloads over one protocol:

* `change_allocation(i_memory_allocator*, count)` — records the
  allocator, then forwards to the count-only overload (:398-402).
* `change_allocation(count)` — the protocol (:409-453): capture old
  allocator; allocate fresh via (old ? old : g_allocator); on failure
  return false with the array untouched; move-construct the surviving
  prefix; default-construct the inactive range; destroy + deallocate
  the old block through the old allocator.

Primitive `primitive_array` keeps that exact two-overload shape (the
count-only overload has no `g_allocator` fallback — a null recorded
allocator traps via POSIT, per the "no fallback pre-init" decision);
the impl is then a single function with **one** allocator source at a
time, not three args:

```
change_allocation(i_allocator* allocator, isize count):
    allocator_ = allocator            // record (fat :400)
    return change_allocation(count)   // forward

change_allocation(isize count):
    POSIT(count >= 0)
    if (count == size_reserved && data != nullptr): return true   // no-op
    if (count == 0): cleanup(); return true                       // release
    overflow-check(count * sizeof(T)) before multiply           // UB guard
    POSIT(allocator_ != nullptr)
    fresh = allocator_->allocate_raw(bytes, alignof(T)); if (!fresh) return false
    move-construct surviving prefix into fresh
    destroy + scrub + deallocate old block through allocator_ (producer)
    adopt fresh block; size_reserved = count; size_ = survive; return true
```

Differences from the current impl, each tied to a finding above:

* **No `old` parameter, no impl function.** The recording overload
  saves nothing; the single protocol reads the recorded allocator.
  Re-homing to a *different* allocator is expressed the fat way:
  record-then-resize (`change_allocation(new_alloc, count)` records,
  then the count path allocates through the *new* allocator and frees
  the old block through... — note fat does this correctly: it captures
  `old_allocator` *before* `allocator_set` (:412 vs :422) and frees
  the old block through it (:447). The primitive recording overload
  must preserve that ordering: capture, record, then protocol frees
  through the captured producer. That capture is one local variable in
  the recording overload — not a third parameter threaded through a
  three-arg impl. (Equivalently: the count path captures
  `producer = allocator_` at entry and the recording overload
  overwrites `allocator_` only after the protocol runs; either order
  is fine, but exactly one place captures, and the zero branch must
  free through the producer — see below.)
* **Same-size shortcut: same allocator only.** `count == size_reserved`
  returns true only when the requested allocator is the recorded one
  (or no allocator was requested). A cross-backend same-size "resize"
  is a real re-home: allocate fresh, move, free old through producer.
  This kills finding 2's wrong-backend free.
* **`cleanup()` reused, not duplicated.** The grow path calls the one
  release helper (destroy active + scrub reserved + deallocate through
  producer). To reuse it, `cleanup()`'s gating splits: the
  destroy/scrub/deallocate steps run when the array owns its block
  (`autofree`); the descriptor reset (`data=nullptr`, sizes zero) is
  unconditional. Grow calls the same helper after the fresh block's
  prefix is move-constructed. One copy of the release protocol.
  (`autofree` semantics note: today `cleanup()` skips destroy entirely
  when `autofree == false` — correct for moved-from (data==nullptr,
  nothing to destroy) but wrong for borrowed arrays holding live
  elements. The collapse keeps `autofree` gating on destroy/scrub/
  deallocate only; borrowed-element destruction remains the borrower's
  problem, documented on the field. No behavior change for any
  current caller — no borrowed-with-elements array exists in-tree.)
* **No default-construct of the inactive range** stays (primitive
  pushes construct on append; fat's `T{}` range-fill at
  `tachyon_containers.h:434-436` is fat-only).
* **Overflow check before multiply stays** (`:498-502`), signed
  overflow is UB.
* **`destroy_active_range` deleted** (finding 4). Its only plausible
  future use (truncate without reallocating) is `change_allocation`
  with a smaller count, which already covers it.
* **Fat dead twins deleted:** `change_allocation_raw` and `allocate`
  (`tachyon_containers.h:456-485`) — zero callers tree-wide, one of
  them self-marked BROKEN. Fat `change_allocation` itself is
  untouched (its shape is the model; its own latent
  record-before-capture ordering at :400/:412 is pinned by the same
  audit note but fixing fat is out of scope here — primitive impl
  must not copy the bug).

### Callers (no signature changes)

* `tachyon_entity.h` validator: 11 sites, all
  `change_allocation(allocator, size()+1)` growth or
  `change_allocation(&pool, 0)` release — both overloads keep their
  signatures, so zero call-site churn except the holder release
  triplets. The three `&pool, 0` ×4 + `pool.reset()` blocks collapse
  to one `subsystem_context::release_validation()` helper
  (count-only `change_allocation(0)` ×4 on the four arrays + pool
  reset), called from `g_subsystem_add` / `subsystem_validate` /
  `g_subsystem_reset`.
* Probes (out-of-repo, not edited): `primitive_change_allocation_check`
  (re-home pool→fat, grow/shrink/zero, destructor), `primitive_allocator_audit_check`
  (re-home-to-zero through OLD allocator, exhaustion leaves array
  untouched), `primitive_zero_check` (scrub-before-free), `primitive_ownership_check`
  (move-only growth), tbody6 (fat subsystem test). All must stay
  green; one new probe case is added to the audit check: cross-backend
  same-size rehome (finding 2) — allocates via new backend, frees old
  block through old backend, values preserved.

### Verification

`g++ -std=c++20 -O0 -I.` probe suite + tbody6 (below). Bazel still
absent in this environment; same caveat as all prior rounds.

## Proposal: registration + validation wiring (2026-12-16 ~19:07 UTC)

Survey of `*_init` / `*_context` across `tachyon_library/source` (git
`HEAD` at time of writing, subagent-verified file:line).

### Inventory

`*_init` (5 production functions + test wrappers):
`library_context_init` (`tachyon_library.cpp:876-927`, the bootstrap),
`platform_init` (`tachyon_platform_linux.cpp:176`, windows `:267`),
`asset_machinery_init` (`tachyon_library.cpp:561-572`),
`thread_self_init` (`tachyon_threading.cpp:36-62`, per-thread),
`command_init` (`tachyon_command.cpp:16-45`). No other `*_init`.

`*_context` (6 types): `entity_context` (`tachyon_entity.h:63-66`),
`subsystem_context` (`tachyon_entity.h:501-521`),
`library_context` (`tachyon_internals.h:168-182`),
`thread_context` (`tachyon_threading.h:54-60`),
`command_context` (`tachyon_command.h:132-161`),
`linux_context` (`tachyon_platform_linux.h:9-12`, empty).

Globals: every `g_*` except `g_subsystem`/`g_entity` is a pointer,
null until its `*_init` runs. `library_context_init` sets
`g_library`/`g_root_allocator`/`g_allocator`/`g_allocator_lock`/
`g_logger` (`tachyon_library.cpp:887-898`), then calls
`platform_init` (`:916`) and `asset_machinery_init` (`:919`).
`thread_self_init` and `command_init` are never called from
`library_context_init`; they are per-thread/entry-point calls.

### Facts that constrain the design

1. **Zero real callers.** `subsystem_register`/`subsystem_validate*`/
   `g_subsystem` have no callers outside `tachyon_entity.h` and the
   AI test. Table is always empty in engine builds.
2. **Static-init registration is unsafe as-is.** `extern subsystem_context
   g_subsystem` (`tachyon_entity.h:528`, defined `tachyon_entity.cpp:5`)
   has non-constexpr constructor; a namespace-scope static in another
   TU calling `subsystem_register` before `tachyon_entity.cpp`
   initializes touches `i_record_size` with constructor not run
   (BSS-zero coincidence: `size_reserved=0`, not `64*1024`).
   `uuid_generate()` itself is pre-init safe (libuuid,
   `tachyon_platform_linux.cpp:129-141`) except its error path needs
   `g_logger`.
3. **ENG already has a broken attempt.**
   `tachyon_engine/source/platform_vulkan.cpp:94`:
   `bool _vulkan_register_subsystem = subsystem_register({"tachyon.library","tachyon.logger"});`
   — no such overload exists in LIB. ENG also has a parallel fat
   system: `platform_subsystem`/`platform_context`
   (`tachyon_engine/source/platform_common.h:33-56`,
   `g_platform`), `fstring` + `array<fstring>`, callback table
   (init/tick/destroy/window/vulkan_surface_create).
4. **Real dependency order is knowable from call sites:** 
   `library_context_init` (root allocator+logger) → `platform_init`
   (`g_linux`, termios) → `asset_machinery_init` (`g_asset`) →
   `thread_self_init` (per thread) → `command_init` → `render_init`
   (ENG). See `vmec_main.cpp:47,52,77-86`,
   `vmec_graphical.cpp:56-61`. The invented 13-row spec in the AI
   test (singular `container` + plural `containers` as separate
   rows) does not match this.

### Proposed setup (no code yet)

**Registration — per-module static, primitive-only:**
Each subsystem module gets one file-scope line next to its own code,
using the existing signature (fix ENG's broken call to match):

```cpp
// in tachyon_threading.cpp (library) / platform_vulkan.cpp (engine)
namespace { bool _registered_thread = subsystem_register(
    "thread", { "library" }); }
```

Deps are the real prerequisites read off the `*_init` call chain,
names = context/global names (`library`, `platform`, `assets`,
`thread`, `command`, `entity`), not the invented set:

| subsystem | deps | source |
|---|---|---|
| `library` | — | root; sets `g_allocator`/`g_logger` (`tachyon_library.cpp:894-898`) |
| `platform` | `library` | called at `:916`, needs allocator+lock |
| `assets` | `library`, `platform` | called at `:919`, after platform |
| `entity` | — | `g_entity = new entity_context{}` static (`tachyon_entity.cpp:4`), no `*_init` |
| `thread` | `library` | `thread_self_init` needs `g_root_allocator` (`tachyon_threading.cpp:38`) |
| `command` | `library`, `thread` | `command_init` after `thread_self_init` (`vmec_graphical.cpp:56-59`) |

ENG's `platform_subsystem` stays fat-side (callback table is its
raison d'être); its `subsystem_dependencies` field should either be
filled from this table at init or deleted as duplication. LIB's
primitive table is the dependency graph only — no callbacks, no
`void* context`.

**Validation — two gates, existing functions:**
1. Boot gate inside `library_context_init`, after
   `g_allocator`/`g_logger` are set (`tachyon_library.cpp:898`) and
   before `platform_init` (`:916`): call `subsystem_validate()`;
   on `!is_valid`, print errors via `g_logger` (now safe) and
   `TYON_BREAK()`. This is the only place the full graph is known
   complete (all statics registered), and the logger exists to
   report with. Alternatively `subsystem_validate_self_or_trap`
   per-subsystem at each `*_init` if a hard trap at the exact
   failing init is preferred over one early report.
2. Per-subsystem self-serve: each `*_init` calls
   `subsystem_validate_self_or_trap("<name>")` on entry. Cheap
   after first run (cached `validation_runs`), catches a module
   whose deps were registered late.

**Init-order safety fix (required before any static registration):**
make `subsystem_context` construction order-independent. Options:
(a) `constinit` + `constexpr` pool constructor (constant
initialization precedes all dynamic init — pool ctor is trivial
field writes, `tachyon_primitive_containers.h:293-298`; records/ids
arrays are `= {}` value-init, already constant-initializable;
`subsystem_validation`'s `primitive_array` members are default
descriptors, also constant-init) — keeps `extern`, no accessor;
(b) revert to function-local static accessor (first-call
construction) — reintroduces the `g_*()` call syntax just removed;
(c) explicit `subsystem_init()` called from `main` before any
registration — registration then cannot be static-init.
Recommend (a): with `constinit`, `extern subsystem_context
g_subsystem;` is fully constructed (BSS, zero-dynamic-init) before
any TU's dynamic init runs, which is exactly the property the
function-local static provided, without the accessor.

### Open questions

* Engine vs library split: `render`/`ui`/`vulkan`/`sdl` live in ENG,
  `library`/`platform`/`assets`/`thread`/`command`/`entity` in LIB.
  One table (`g_subsystem`) spans both — registration statics in
  ENG TUs link into the same binary; fine if LIB is always linked.
* Duplicate `"container"`/`"containers"` rows in the test spec are
  invented; real spec above has no such pair. Test spec replaced
  when real registration lands.
* `subsystem_lookup_name`/`_id_by_name` take explicit
  `const subsystem_context&` (no `g_subsystem` fallback) — either
  bind to `g_subsystem` or delete; currently dead.

### Appendix: full subagent survey (2026-12-16, persisted verbatim)

Base paths: `LIB=/local/repos/vmec_repo/vmec/external/tachyon_library/source`,
`VMEC=/local/repos/vmec_repo/vmec/source`, `ENG=/local/repos/vmec_repo/vmec/external/tachyon_engine/source`.

#### A. `*_init` inventory (LIB production)

Negative findings: **no** `init_*` function definitions and **no**
`*_initialize*` function definitions exist in LIB (only locals
`next_initialized`/`uninitialized` at `LIB/tachyon_entity.h:446,473`,
and macro variable `_profile_init` at `LIB/tachyon_library.h:718`).
There is no `logger_init`, entity `*_init`, config `*_init`, or
thread-subsystem init function in LIB. Only five named `*_init`
functions exist in LIB production code, plus a pre-init subsystem
registry not named `*_init`.

1. **`library_context_init`** — decl `LIB/tachyon_internals.h:185`,
   def `LIB/tachyon_library.cpp:876-927`. `void library_context_init(library_context* arg)`.
   Double-init guard on `arg->initialized` (`LIB/tachyon_internals.h:170`)
   via `fmt::print` + `TYON_BREAK()` (`LIB/tachyon_library.cpp:879-886`,
   no logger on this path). Sets `g_library=arg` (:887),
   `g_program_epoch=time_now()` (:888). If `arg->global_allocator==nullptr`,
   `arg->global_allocator=new memory_system_allocator()` (:889-893).
   Sets `g_root_allocator` (:894), thread-local `g_allocator` (:895, def
   `LIB/tachyon_library.cpp:16`), `g_allocator_lock=&arg->global_allocator_lock`
   (:896; member `LIB/tachyon_internals.h:174`), `g_logger=&arg->default_logger`
   (:898; `logger` defaults `LIB/tachyon_internals.h:57-78`,
   `log_filename="latest.log"` :69). Opens/truncates log file,
   `fs::canonical`, first `TYON_LOGF` (:902-907). `g_little_endian=test_little_endian()`
   (:910, def :1101-1114). `g_null_read`/`g_null_write=malloc(1'000'000'000)`
   each (:912-913, raw `malloc`, not `g_allocator`). Calls `platform_init()`
   (:916), then `asset_machinery_init()` (:919), logs home dir (:922-923),
   sets `arg->initialized=true` (:926). Does **not** set `g_taint_allocator`
   (zero at `LIB/tachyon_library.cpp:17`, lock assignment commented out
   :897), `g_thread`, `g_command`, `g_linux` (except via `platform_init`),
   `library_context::null_read/null_write` (`LIB/tachyon_internals.h:178-179`,
   untouched), or `g_switch_logger` (declared `LIB/tachyon_library.h:200`,
   no definition found anywhere).
   This **is** the bootstrap; it creates the allocator/logger pointers rather
   than assuming them. Assumes: non-null caller-owned `library_context`
   (dereferenced unchecked at :879; all in-tree callers pass a stack/static
   `library_context _library = {}`), C-runtime heap for
   `new memory_system_allocator` (ctor `LIB/tachyon_allocators.cpp:76-79` is
   `PROFILE_SCOPE_FUNCTION()` only; allocations are `malloc` at :86,106,113,120),
   `std::filesystem`, `fopen`, `fmt`. Starts with `TIME_SCOPED_FUNCTION()` (:878;
   macro `LIB/tachyon_library.h:67-70`, empty when Tracy off :77; when on,
   `time_scope` dtor `LIB/tachyon_library.cpp:431-458` logs via `TYON_BASE_LOGF`,
   i.e. needs `g_logger` by destruction time — satisfied mid-function).
   `library_context` has **no explicit constructor/init function**; aggregate
   member defaults (`LIB/tachyon_internals.h:168-182`: `initialized=false`,
   `global_allocator=nullptr`, default mutexes/logger/empty arrays) are the
   initialization.
   Top-level caller in every binary/test: `VMEC/vmec_main.cpp:47` (in `main()`),
   `LIB/tests/tachyon_lib_tests_core.cpp:107`, `LIB/tests/tachyon_lib_tests_cuda.cu:25`,
   `LIB/tests/tachyon_lib_tests_cuda_dll.cu:25`, `LIB/build_control/tachyon_lib_unity_tests.cpp:14`,
   Catch2 wrapper `test_init()` `LIB/tests/unity_catch2_core.cpp:28` invoked from
   `Catch::EventListenerBase::testRunStarting` (:39-42), VMEC tests `tmp_vmec_init()`
   `VMEC/tests/vmec_test_core.cpp:19` and `VMEC/tests/vmec_test_cuda_core.cu:22`,
   ENG `prototyping/tachyon_prototyping_main.cpp:25`, ENG tests, ENG `main.cpp:10`.
   Nothing inside LIB calls it.

2a. **`platform_init` (Linux)** — decl `LIB/tachyon_platform_common.h:147`,
   def `LIB/tachyon_platform_linux.cpp:176-214`. `PROC platform_init() -> fresult`
   (`fresult==bool`, `LIB/tachyon_library.h:124`).
   `g_linux=memory_allocate<linux_context>(1)` (:179; empty struct
   `LIB/tachyon_platform_linux.h:9-12`, extern :14, def `nullptr`
   `LIB/tachyon_platform_linux.cpp:23`). Saves original stdin termios into
   file-statics `linux_original_terminal_mode`/`_valid` (:26-27, set :190,204),
   clears `ECHO|ICANON`, `tcsetattr(TCSAFLUSH)`, `atexit(linux_restore_terminal_mode)`
   (:181-205), sets stdin `O_NONBLOCK` via `fcntl` (:208-209), `setvbuf(stdout,nullptr,_IONBF,0)`
   (:211). Returns `true` unconditionally (:213); failures only `TYON_ERROR` (:185,198).
   **Cannot run pre-`library_context_init`.** `memory_allocate<T>` (`LIB/tachyon_library.h:420-427`)
   does `std::scoped_lock{*g_allocator_lock}` (:424) then `g_allocator->allocate<T>()` (:426)
   — both null before row 1 steps :894-896. Error paths need `g_logger` (set :898 before
   this is called). `PROFILE_SCOPE_FUNCTION()` (:178; empty unless `TRACY_ENABLE`).
   Uses POSIX/`termios`/`poll` headers only.
   Only caller: `library_context_init` at `LIB/tachyon_library.cpp:916`, after
   endian/null-pages, before `asset_machinery_init()` (:919). Return value ignored.
   No other caller in LIB or VMEC.

2b. **`platform_init` (Windows)** — def `LIB/tachyon_platform_windows.cpp:267-327`.
   Sets **no** `tyon::g_*` (no Windows context global; `LIB/tachyon_platform_windows.h`
   only has a typedef). `AllocConsole()`, `SetConsoleTitleA`, menu greying, rebinds
   `*stdin/*stdout/*stderr` via `_open_osfhandle`/`_fdopen`, `setvbuf(..._IONBF)`,
   `SetConsoleMode(ENABLE_VIRTUAL_TERMINAL_*)`, `_setmode(_O_BINARY)`, `SetConsoleOutputCP(65001)`
   (:276-321). Ends with two `TYON_LOG` (:323-324).
   Allocator-free internally except `std::string console_name` (:283, std heap) — but the
   trailing `TYON_LOG` needs `g_logger`, and in-tree it only runs after row 1 sets it.
   Same single call site `LIB/tachyon_library.cpp:916`.

3. **`asset_machinery_init`** — decl `LIB/tachyon_assets.h:49-50`, def
   `LIB/tachyon_library.cpp:561-572`; helpers `asset_enumerate_files` def :574-627,
   `asset_machinery_register_type` def :692-701. `void asset_machinery_init()`.
   `g_asset=memory_allocate<asset_machine>(1)` (:566; struct `LIB/tachyon_assets.h:41-47`).
   `search_paths.change_allocation(20)`, `assets.change_allocation(100)` (:567-568).
   `push_tail(file_self_directory())` (:570; Linux `LIB/tachyon_platform_linux.cpp:29-35`,
   Windows `LIB/tachyon_platform_windows.cpp:11-19`, both `std::filesystem::canonical`).
   Then `asset_enumerate_files()` (:571) recursively scans (≤1000 files/path),
   `linear_search`+`push_tail` into `assets`, `TYON_LOGF` throughout. `asset_types` array
   is **not** preallocated. `asset_machine::initialied` (misspelled, `LIB/tachyon_assets.h:46`)
   is never set `true` anywhere (only occurrence is the declaration). No re-init guard:
   each call overwrites `g_asset`, leaking the prior machine.
   `asset_machinery_register_type(name,type,loader,unloader)` (:693-701) does
   `g_asset->asset_types.push_back(...)` with no null check; only caller is dead file
   `VMEC/old_vmec_graphical.cpp:1982`.
   **Cannot run pre-init.** `memory_allocate` needs `*g_allocator_lock`+`g_allocator`
   (`LIB/tachyon_library.h:424-426`). Fat `array::change_allocation` (`LIB/tachyon_containers.h:409-453`)
   falls back to `g_allocator` when no stored allocator (:412-414) and `ERROR_GUARD`s via
   logger (:450-451). `TIME_SCOPED_FUNCTION()` (:564) logs on exit (Tracy builds). Assumes
   working directory/filesystem valid for `canonical()`/recursive iteration.
   (i) Inside `library_context_init` `LIB/tachyon_library.cpp:919`, after `platform_init` (:916).
   (ii) **Again** explicitly in `VMEC/vmec_main.cpp:77`, after `library_process_cmdline_args`
   (:52), before `globals_init` (:78) — resets `search_paths` to self-dir only.
   (iii) **Again** inside `vmec::globals_init` at `VMEC/vmec_globals.cpp:73` (def :29), then
   pushes `"data"` path (:74) and calls `asset_enumerate_files()` (:75). Net effect in VMEC:
   three `g_asset` allocations, first two leaked/overwritten.

4. **`thread_self_init`** — decl `LIB/tachyon_threading.h:73`, def
   `LIB/tachyon_threading.cpp:36-62`; `thread_destroy` def :64-74 is the teardown counterpart.
   `PROC thread_self_init(thread_options options) -> fresult`.
   `g_allocator=g_root_allocator` (:38, thread-local). `TYON_LOGF` (:39).
   `g_thread=memory_allocate<thread_context>(1)` (:41; thread-local def :6, decl
   `LIB/tachyon_library.h:205`; struct `LIB/tachyon_threading.h:54-60`). Copies `options` (:42),
   `g_thread->id=uuid_generate()` (:44), `thread_self_name(short_name)` (:47; Linux
   `LIB/tachyon_platform_linux.cpp:144-154`, Windows stub `LIB/tachyon_platform_windows.cpp:62-66`),
   optional `thread_self_background_priority()` (:49-50). `ERROR_GUARD`s block sizes
   ∈(0,10GiB) (:52-55). `g_thread->permanant=g_root_allocator` (:57, alias only —
   `permanant_block_size` otherwise unused; placement-new commented out :59).
   `g_thread->scratch=new memory_stack_allocator{scratch_block_size}` (:58) **then** redundant
   placement-new re-construction into the same storage (:60), leaking the first object's
   `std::vector` blocks (ctor `LIB/tachyon_library.cpp:92-116` `malloc`s a block :98 and uses
   `std::vector<buffer> blocks`/`entries`, `LIB/tachyon_library.h:316-317`). Always returns
   `true` (:61). Does **not** touch `g_thread_subystem` (misspelled def
   `LIB/tachyon_threading.cpp:5`; header symbol `g_thread_subsystem` `LIB/tachyon_threading.h:8`
   is never defined) nor `thread_subsystem::threads` (`LIB/tachyon_threading.h:62-65`, never appended).
   **Cannot run pre-init.** Requires `g_root_allocator` set by row 1 (:894) — no null check at
   :38, so pre-init it sets `g_allocator=nullptr` and `memory_allocate` (:41) then dereferences
   null `*g_allocator_lock`/`g_allocator`. Requires `g_logger` (:39,45). Platform `uuid_generate`
   (Linux `LIB/tachyon_platform_linux.cpp:129-141`; Windows `LIB/tachyon_platform_windows.cpp:48-57`).
   `g_allocator_lock` is a plain global (`LIB/tachyon_library.cpp:18`), shared across threads once set.
   **Not** called by `library_context_init`. Per-thread/entry-point callers, all after row 1:
   main thread `VMEC/vmec_main.cpp:86` (options :81-85; after row 1, cmdline, asset re-init,
   `globals_init`); graphical thread `VMEC/vmec_graphical.cpp:56` in `graphical_thread()` (before
   `command_init` :59, `render_init` :61); ENG `tachyon_render.cpp:22` in `render_thread()` (before
   `render_init` :24); ENG prototyping `tachyon_prototyping_main.cpp:39` and ENG tests (comment
   there: "thread_self_init comes after logging subsystem"); CUDA magik `VMEC/cuda/magik/magik_main.cu:15`
   in `initialize_renderer()` (called from `run()` :212) — that file contains **no**
   `library_context_init` call, so its `g_root_allocator`/`g_logger` must have been set by another TU
   beforehand.

5. **`command_init`** — decl `LIB/tachyon_command.h:163`, def `LIB/tachyon_command.cpp:16-45`;
   helper `command_add` def :47-56. `PROC command_init() -> fresult`.
   `g_command=memory_allocate<command_context>(1)` (:18; extern def `nullptr` :5, decl
   `LIB/tachyon_command.h:179`; struct :132-161). Null check + `TYON_ERROR` + `return false`
   (:19-22) — unreachable for `count==1` since `memory_allocate` returns null only for `count<=0`
   (`LIB/tachyon_library.h:423`) or a broken allocator. `command_string_queue.change_allocation(50)`
   (:25). Registers two defaults via `command_add`: `list`/`help` execute→`command_list_commands`
   (:26-33) and `log_debug_break` property (:35-42), storing uids in `c_list`/`c_log_debug_break`.
   `command_add` sets `arg->id=uuid_generate()` (:53) and `g_command->command_list.push_tail(*arg)` (:54).
   **Cannot run pre-init.** `memory_allocate` needs allocator+lock; `uuid_generate` needs platform
   UUID lib (its null-UUID `ERROR_GUARD` path needs logger, `LIB/tachyon_platform_linux.cpp:137` /
   `LIB/tachyon_platform_windows.cpp:54`). Does not itself depend on `platform_init` terminal setup
   (that affects later `command_read_console`, `LIB/tachyon_command.cpp:116-300`).
   Never called from `library_context_init` or `vmec_main` main thread. Callers:
   `VMEC/vmec_graphical.cpp:59` (graphical thread, after its `thread_self_init` :56 and `g_graphical`
   alloc :57, before `render_init` :61); ENG `prototyping/tachyon_prototyping_main.cpp:42`, ENG tests
   `tachyon_vulkan_tick.cpp:53`, `vulkan_basic_init.cpp:53` (each after `thread_self_init`).

6. **`test_init`** (test harness only) — `LIB/tests/unity_catch2_core.cpp:22-33`;
   `tmp_vmec_init` — `VMEC/tests/vmec_test_core.cpp:12-38`, `VMEC/tests/vmec_test_cuda_core.cu:15-27`.
   Test wrappers only: construct `static library_context _library = {}` (:20 / local `{}`), call
   `library_context_init` (:28 / :19,:22), set `g_logger->console_output_enabled=true` (:29 / :21,:24).
   VMEC versions also call `file_set_working_directory(...)` before init (:14/:17). Same requirements
   as row 1. Catch2 `EventListenerBase::testRunStarting` → `test_init()` (`LIB/tests/unity_catch2_core.cpp:39-42`);
   VMEC equivalents `VMEC/tests/vmec_test_core.cpp:45-48`.

Adjacent post-init filler (not named `*_init`):
- `library_process_cmdline_args(int argc, char** argv)` — `LIB/tachyon_library.cpp:1062-1097`, decl
  `LIB/tachyon_internals.h:187`. Parses argv, `g_library->cmdline_arguments.push_tail(...)` (:1095).
  Requires row 1 done (`g_library`, `g_allocator` for fat array, `g_logger` for `TYON_LOG(F)`). Not
  called inside `library_context_init`. VMEC caller: `VMEC/vmec_main.cpp:52`, immediately after row 1
  (+ logger flag :49). Also LIB tests `tachyon_lib_tests_core.cpp:109`, `tachyon_lib_tests_cuda.cu:27`.
- `config_file_load_strings(fstring)` — `LIB/tachyon_config.cpp:6-94`, decl `LIB/tachyon_config.h:20`.
  **Not** an init function, but a consumer that assumes `thread_self_init` already ran:
  `push_allocator{g_thread->scratch}` (:8) and `change_allocation(g_thread->permanant,100)` (:15)
  dereference `g_thread` unchecked; `file_load_binary` default allocator is `g_allocator`
  (`LIB/tachyon_platform_common.h:124`). Only in-tree caller is ENG prototyping `prototype_start()`
  (`ENG/prototyping/tachyon_prototyping_main.cpp:8`), after rows 1+4+5.

#### B. Pre-init subsystem registry and implicit/static initialization (no `*_init` name)

These live in `LIB/tachyon_entity.h:148-714` and are explicitly designed to run **before**
`library_context_init` ("this runs before library_context_init where g_allocator does not
exist yet", :148-156; static holder rationale across TUs :523-527).

- `subsystem_register(primitive_string, primitive_span<primitive_string>) -> bool` — def
  `LIB/tachyon_entity.h:536-560`. Appends row to `g_subsystem.records[64]`/`ids[64]`,
  `i_record_size++` (:545-558); mints `ids[i]=uuid_generate()` (:549); invalidates cached
  validation via `release_validation()` (:553-557). Empty name → `TYON_PRIMITIVE_POSIT_GOOD`
  (:541) = `TYON_BREAK()` only (`LIB/tachyon_code_helpers.h:187-188`, raise SIGTRAP/ud2,
  **no logger/allocator**). Table full (≥64) → `false` (:543-544).
  Designed pre-init: storage is static (`subsystem_context g_subsystem`, def `LIB/tachyon_entity.cpp:5`,
  decl `LIB/tachyon_entity.h:528`; `primitive_allocator<64*1024> pool` member :503, ctor
  `LIB/tachyon_primitive_containers.h:293-298` trivial, inline byte array, no heap). Caveat:
  normal path needs only platform `uuid_generate`; its internal null-UUID `ERROR_GUARD`
  (`LIB/tachyon_platform_linux.cpp:137`) would dereference null `g_logger` if it ever fired pre-init.
  **No production caller in LIB or VMEC.** Test only: `LIB/tests/ai_generated/entity_subsystem_order.cpp:60-72`
  (13 rows). One ENG static-initializer with a textually different call form:
  `bool _vulkan_register_subsystem = subsystem_register({"tachyon.library","tachyon.logger"});` at
  `ENG/platform_vulkan.cpp:94` — no matching `(const char*, const char*)` overload exists in LIB
  (only the :536 signature).
- `subsystem_validate() -> const subsystem_validation&` — def `LIB/tachyon_entity.h:581-595`.
  Cached Kahn validation over `subsystem_table()` (:566-573) using `&g_subsystem.pool` (:590-591);
  reruns only when `validation_runs==0` (:584-593).
  Pre-init capable: all storage via the passed fixed pool `primitive_allocator`
  (`LIB/tachyon_primitive_containers.h:286-365`); exhaustion reported as `storage_exhausted`
  (`LIB/tachyon_entity.h:173`), never via logger. No production caller in LIB/VMEC. Test:
  `entity_subsystem_order.cpp:77` (after `subsystem_reset()` :25; itself after Catch2
  `test_init`/`library_context_init`, though it does not need them).
- `subsystem_validate_subsystems(i_allocator*, primitive_span<subsystem_record>) -> subsystem_validation` — def
  `LIB/tachyon_entity.h:254-484`. The one Kahn validator; writes
  `nodes/errors/initialization_order/initialization_layers` (:202-209) through the passed allocator;
  cycle/duplicate/unknown/self-dep errors as data (:467-482). Pre-init capable **iff** caller passes
  the primitive pool (as `subsystem_validate` does). Uses only `primitive_array`/`primitive_string`
  (`LIB/tachyon_primitive_containers.h:367-653`); `primitive_array::change_allocation(0)` path
  (:478-483) frees without allocator deref. Called only by `subsystem_validate` (:590).
- `subsystem_validate_self(name)` / `subsystem_validate_self_or_trap(name)` / `subsystem_reset()` /
  `subsystem_table()` — defs `LIB/tachyon_entity.h:605-654`, `:661-668`, `:674-680`, `:566-573`.
  Self-serve dep-order proof (:597-603 comment); `_or_trap` hard-traps via `TYON_PRIMITIVE_POSIT_GOOD`
  (:666-667, no logger); `subsystem_reset` zeroes table, releases cached blocks, resets pool
  (:674-680, `release_validation` :513-520 → `change_allocation(0)`×4 + `pool.reset()` :519).
  Pre-init capable (POSIT traps are allocator/logger-free). Test only: `entity_subsystem_order.cpp:25,105,139`.
  No LIB/VMEC production caller.
- `entity_register_name(uid, fstring)` / `entity_allocate<T>()` / `entity_lookup_*` —
  `LIB/tachyon_entity.h:109-146`, `:723-732`. Writes `g_entity->names[id.uuid]=name` (:118);
  duplicate → `TYON_ERRORF` (:115). `g_entity` is `new entity_context{}` at static init
  (`LIB/tachyon_entity.cpp:4`; `std::unordered_map<uid,fstring>` `LIB/tachyon_entity.h:63-66`;
  comment :67-69 "Don't need it to be manually initialized… fundamental subsystem" — there is
  **no** entity init function). Normal path works pre-`library_context_init` because `g_entity`
  allocation happens in static init (std heap `new`); duplicate-name error path needs `g_logger`.
  `entity_allocate` additionally needs fat-array `g_allocator` (push_tail auto-grows,
  `LIB/tachyon_containers.h:462-473`) → post-init only unless array preallocated with explicit allocator.
  `entity_allocate` used in LIB tests (`tachyon_lib_tests_core.cpp:141,154`).

Implicit initializers that run before any `*_init` (static/constructors):
- Globals zero/epoch at `LIB/tachyon_library.cpp:12-29`: `g_program_epoch=time_now()` (:12,
  `chrono::steady_clock::now`, no alloc), `g_little_endian=true`, `g_log_largest_category=0`,
  `g_root_allocator=nullptr` (:15), `thread_local g_allocator=nullptr` (:16), `g_taint_allocator`
  zero (:17), `g_allocator_lock=nullptr` (:18), `g_taint_allocator_lock={}` (:19),
  `g_null_read/write` null `raw_pointer` (:21-22), `g_library=nullptr` (:24), `g_logger=nullptr` (:25),
  `g_asset_stub={}` (:26), `g_asset=nullptr` (:27). Decls for all: `LIB/tachyon_library.h:182-205`
  (note "make sure to initialize Pointer Types before using", :181). Other subsystem globals start
  null: `g_command` `LIB/tachyon_command.cpp:5`, `g_thread`/`g_thread_subystem`
  `LIB/tachyon_threading.cpp:5-6`, `g_linux` `LIB/tachyon_platform_linux.cpp:23`.
- Allocator constructors used as init: `memory_system_allocator()` `LIB/tachyon_allocators.cpp:76-79`
  (empty body); `memory_heap_allocator()` `LIB/tachyon_allocators.cpp:6-10` (**logs**
  `TYON_LOG("New heap block")` → requires `g_logger` already set; all its methods are stubs
  returning null/default :12-74); `memory_stack_allocator(isize)` `LIB/tachyon_library.cpp:92-116`
  (`std::malloc` block :98, `std::vector` reserve/push :107-108, no `g_allocator`/`g_logger` use —
  pre-init capable in isolation); `primitive_allocator<N>()` `LIB/tachyon_primitive_containers.h:293-298`
  (pre-init safe, inline pool); `push_allocator(i_allocator*)` `LIB/tachyon_allocators.h:15-20`
  (saves/restores thread-local `g_allocator`; itself reads `g_allocator` unchecked).
- Logger has **no** init function: `logger` is a default-constructed member of caller-owned
  `library_context`. Every `TYON_LOG*`/`ERROR_GUARD` funnels through templates
  `LIB/tachyon_library.h:1721-1763` → `logger_write_message(g_logger,…)` `LIB/tachyon_library.cpp:727-737`
  → `context->write_message(...)` (:736) — null `g_logger` dereferences. `logger::write_message`
  (:739-873) itself allocates via fat `entries.push_tail` (:772, → `g_allocator`), locks
  `write_lock` (:765), uses `fmt::print` fallback on thread-local recursion guard (:747-762).
- Explicitly pre-init-safe helpers (by inspection): primitive math/containers (headers state
  "no g_allocator, no logging, no library_context_init", `LIB/tachyon_primitive_math.h:3-6`,
  `LIB/tachyon_primitive_containers.h:3-6`); `file_set_working_directory` (`LIB/tachyon_platform_common.cpp:71-81`)
  which guards `if (g_logger) TYON_LOGF else fmt::print` (:74-79) — called before
  `library_context_init` in `VMEC/vmec_main.cpp:42` and VMEC tests; the double-init branch of
  `library_context_init` (above). Everything using fat `array::change_allocation` without a stored
  allocator (`LIB/tachyon_containers.h:413-414`), `memory_allocate<T>`/`memory_allocate_raw`
  (`LIB/tachyon_library.h:424-426`, `LIB/tachyon_library.cpp:41-46`), any `TYON_LOG*`/`ERROR_GUARD`, or
  `g_thread->scratch/permanant` is unsafe before the relevant row-1 step / `thread_self_init`.

#### C. Phantom / dead `*_init`-shaped symbols (referenced, not defined in LIB)

- `entity_init(...)`, `entity_tick`, `entity_destroy`, `entity_search`, `entity_type_definition<T>`,
  `g_entity_type<T>`: appear only in stale test `LIB/tests/tachyon_lib_tests_core.cpp:137-175`
  (`entity_init(test_file)` :157) and a commented ENG line `tachyon_ui.cpp:934`. No definitions exist
  in LIB; `LIB/tachyon_entity.h:92-97` comments that a forced tick/init/destroy interface was abandoned.
- `TIME_SCOPED_ACCUMULATED*` macro with `static bool _profile_init` (`LIB/tachyon_library.h:716-730`):
  macro definition only; no uses found in LIB/VMEC/ENG.
- `g_switch_logger` (`LIB/tachyon_library.h:200`): declared, never defined/assigned.
  `g_taint_allocator` (`LIB/tachyon_library.h:187`, `LIB/tachyon_library.cpp:17`): zero, never assigned
  (only commented code `LIB/tachyon_library.cpp:1307-1334`). `g_thread_subsystem` (header spelling
  `LIB/tachyon_threading.h:8`) vs `g_thread_subystem` (definition spelling `LIB/tachyon_threading.cpp:5`):
  different symbols, neither ever assigned/used. `asset_machine::initialied` (`LIB/tachyon_assets.h:46`):
  never read/written after value-init `false`.
- Out of scope but present downstream: ENG has its own `render_init`/`ui_init`/`vulkan_init`/`sdl_init`/
  `mesh_init` (`ENG/tachyon_render.cpp:34`, `ENG/tachyon_ui.cpp:13`, `ENG/platform_vulkan.cpp:2994`,
  `ENG/platform_sdl.cpp:41`) — not in LIB; they are consumers reached after `thread_self_init`/`command_init`,
  e.g. `render_init` from `VMEC/vmec_graphical.cpp:61`.

#### D. Boot sequence (facts, in order)

**Canonical VMEC binary** — `VMEC/vmec_main.cpp:36-151` (`main`):

0. Static init (before `main`): all `g_*` null/epoch values above (`LIB/tachyon_library.cpp:12-29`),
   `g_entity=new entity_context{}` (`LIB/tachyon_entity.cpp:4`, std-heap unordered_map), `g_subsystem`
   zero + primitive pool ctor (`LIB/tachyon_entity.cpp:5`, `LIB/tachyon_primitive_containers.h:293-298`).
   Available: std heap (`new`/`malloc`/`std::filesystem`/`fmt`), primitive subsystem registry. **Not**
   available: `g_allocator==nullptr`, `g_allocator_lock==nullptr`, `g_root_allocator==nullptr`,
   `g_logger==nullptr`, `g_library==nullptr`, `g_thread==nullptr`, `g_command/g_asset/g_linux==nullptr`
   → fat containers, `memory_allocate*`, and all `TYON_LOG*` crash if used here.
1. Optional Tracy-profiler wait if `vmec_profile_startup` (`VMEC/vmec_main.cpp:35,38-41`, default false).
   `file_set_working_directory(file_self_directory()+"/..")` (:42) — pre-init-safe per §B (explicit
   `g_logger` guard, `LIB/tachyon_platform_common.cpp:74-79`).
2. `library_context _library = {}` (:45) — aggregate defaults, `global_allocator=nullptr`, `initialized=false`.
3. `library_context_init(&_library)` (:47) → steps listed in row 1 above: guard → `g_library`/epoch →
   `new memory_system_allocator` (malloc-backed) → **`g_root_allocator`/`g_allocator`/`g_allocator_lock`/
   `g_logger` become valid** (`LIB/tachyon_library.cpp:894-898`) → log file open + first log → endian
   test → 1 GB `malloc` null pages ×2 → `platform_init()` (:916; Linux: `g_linux` alloc + raw/nonblocking
   stdin; Windows: console/ANSI rebind) → `asset_machinery_init()` (:919; `g_asset` alloc,
   `search_paths={self_dir}`, arrays 20/100, file enumeration) → home-dir log → `initialized=true`.
   Available after: library/allocator/logger/endian/null-pages/`g_linux`(Linux)/`g_asset`. Still null:
   `g_thread`, `g_command`.
4. `global=&_global; g_logger->console_output_enabled=true` (`VMEC/vmec_main.cpp:48-49`);
   `library_process_cmdline_args(argc,argv)` (:52) fills `g_library->cmdline_arguments`.
5. `asset_machinery_init()` **again** (:77) — prior `g_asset` leaked, `search_paths` reset to self-dir,
   files re-enumerated.
6. `globals_init(argc,argv)` (:78 → `VMEC/vmec_globals.cpp:29-118`): settings presets
   (`std::unordered_map` presets :32-44), `system_info_fetch()` (:46), `asset_machinery_init()` **a
   third time** (:73) + push `"data"` search path (:74) + `asset_enumerate_files()` (:75), argv scan
   (:80-100), VMEC-global `malloc` null pages (:106-107), reserves, `g_hardware_rng=memory_allocate<std::random_device>(1)` (:116).
7. `thread_self_init(main_options)` (`VMEC/vmec_main.cpp:86`, options :81-85): main thread's
   `g_allocator=g_root_allocator`, `g_thread` alloc + uuid + OS name, `scratch=new memory_stack_allocator`
   (double-constructed, leaked first, `LIB/tachyon_threading.cpp:58,60`), `permanant=g_root_allocator`
   alias (:57).
8. Prototyping block (:89-98), then `std::thread(&graphical_thread)` (:101) + wait on `g_graphical_ready` (:103-105).
9. Graphical thread (`VMEC/vmec_graphical.cpp:21-61`): ENG `tyon::globals` wired (:26-27, separate from LIB
   globals); window/icon via `file_load_image_stb` (:34-35, before its `thread_self_init`);
   `thread_self_init(options)` (:56) — new thread's thread-local `g_allocator`/`g_thread` set from
   `g_root_allocator`; `g_graphical=memory_allocate<...>(1)` (:57); `command_init()` (:59) → `g_command`
   + 2 default commands; `render_init(&render_args)` (:61, ENG). Loop then calls `command_read_console()`/
   `command_proccess_commands()` (:188-189) using shared `g_logger`/`g_command`. Cleanup ends with
   `thread_destroy(g_thread)` on main (`VMEC/vmec_main.cpp:139`).

**Minimal LIB test order** (e.g. `LIB/tests/tachyon_lib_tests_core.cpp:107-109`, Catch2
`unity_catch2_core.cpp:22-32`, unity `build_control/tachyon_lib_unity_tests.cpp:14`):
`library_context _library={}` → `library_context_init` → optionally `library_process_cmdline_args` →
tests run (fat containers/`memory_allocate`/`TYON_LOG` usable; `thread_self_init`/`command_init` never
called). The subsystem-order test (`entity_subsystem_order.cpp`) runs `subsystem_reset/register/validate`
after this, but those calls are allocator-independent per §B.

**ENG order** (for contrast): `library_context_init` → `thread_self_init` → `command_init` → `render_init`
(`ENG/prototyping/tachyon_prototyping_main.cpp:25,39,42`; ENG tests identical at
`tachyon_vulkan_tick.cpp:36,50,53`). The magik entry (`VMEC/cuda/magik/magik_main.cu:6-15,212`) calls only
`thread_self_init` from its own TU.

One structural fact relevant to ordering: LIB is built as a unity TU including `tachyon_library.cpp`,
`tachyon_threading.cpp`, `tachyon_command.cpp`, `tachyon_platform_common/linux/windows.cpp`,
`tachyon_entity.cpp`, `tachyon_containers.cpp`, `tachyon_allocators.cpp` in that order
(`LIB/build_control/tachyon_lib_unity_core.cpp:16-26,29-39`, header include order
`LIB/include_tachyon_lib_core.h:164-190`), so cross-TU static-init order only matters for external
registrants such as the ENG Vulkan static in §B.

#### E. Every `*_context` struct and every `extern g_*` global

Exactly 6 definitions (+2 forward decls). No `windows_context`, no CUDA `_context` type.
Non-definition hits for `_context`/`t_context`/`format_context` are template parameters
(`closure_impl<t_procedure,t_context>` in `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_library.h:882,948,998,1057,1123,1168,1225`),
`fmt::formatter::format(..., format_context&)` params (`tachyon_library.h:1944,1954`), and
`stl_iterator::t_context` alias (`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_containers.h:708`)
— not `tyon` context types.

Type shorthand: `fstring` = `std::basic_string<char>`
(`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_code_helpers.h:144`, STL/heap);
`uid` = `{i64 id; u128 uuid;}` (`tachyon_library.h:1475-1478`, primitive);
`raw_pointer` = `{byte* data;}` (`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_primitive_containers.h:25-27`, primitive);
`tyon::array<T>` = inline descriptor `{pointer<T> data; isize size_,head_size; bool autofree;}`
(`tachyon_containers.h:292-299`) whose backing store is heap-allocated lazily via stored allocator
else `g_allocator` (`tachyon_containers.h:409-414`);
`primitive_array<T>` = inline descriptor `{T* data; isize size_reserved,size_; i_allocator* allocator_; bool autofree;}`
(`tachyon_primitive_containers.h:369-378`), backing store allocated from an explicitly supplied `i_allocator*`;
`memory_allocate<T>(count)` (`tachyon_library.h:419-427`) does `std::scoped_lock lock(*g_allocator_lock); return g_allocator->allocate<T>(count);`
— unchecked derefs, so it requires `g_allocator_lock` and the thread-local `g_allocator` to be set.

**A1. `entity_context`** — `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_entity.h:63-66`
Fields: `std::unordered_map<uid, fstring> names;` (`tachyon_entity.h:65`) — STL heap container;
`uid` key primitive, `fstring` value STL/heap. Only field.
Singleton/global: Declaration: `extern entity_context* g_entity;` (`tachyon_entity.h:69`).
Definition: `entity_context* g_entity = new entity_context{};`
(`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_entity.cpp:4`).
Header comment (`tachyon_entity.h:67-68`): "Don't need it to be manually initialized… fundamental subsystem".
Construction/init point: namespace-scope dynamic initialization in `tachyon_entity.cpp:4` via global
`operator new` (system heap), before `main`. No init function, no other assignment in tree.
Lifetime: static-duration pointer to a heap object; no `delete`/destroy call exists in tree — leaked
until process exit. Consumers deref unconditionally: `entity_register_name` (`tachyon_entity.h:114,118`),
`entity_lookup_name` (`:127-128`), `entity_lookup_id_by_name` (`:137`).
Dependencies: construction needs only system `new` + STL default ctor — not `g_allocator`, not
`g_logger`, not `g_library`, not `g_thread`. Insertions allocate `unordered_map` nodes/`fstring`
storage via system allocator. Duplicate-name path calls `TYON_ERRORF` (`tachyon_entity.h:115`),
i.e. logger-dependent at that call site only.

**A2. `subsystem_context`** — `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_entity.h:501-521`
Fields:
- `primitive_allocator<64*1024> pool;` (`:503`) — embedded fixed bump pool:
  `alignas(16) byte memory[64*1024]{}; isize size_reserved,size_;`
  (`tachyon_primitive_containers.h:287-298`), `: i_allocator`, copy/move deleted (`:300-303`). No heap, no STL.
- `subsystem_record records[64] = {};` (`:504`) — fixed array;
  `subsystem_record{name: primitive_string; dependencies: primitive_span<primitive_string>;}` (`tachyon_entity.h:184-188`);
  `primitive_string{cstring data; isize size_;}` borrowed (`tachyon_primitive_containers.h:608-611`);
  `primitive_span{T* data; isize size_;}` borrowed (`:570-573`). All primitive/borrowed.
- `uid ids[64] = {};` (`:508`) — fixed array of primitive.
- `i64 i_record_size = 0;` (`:509`) — primitive.
- `subsystem_validation validation;` (`:510`) — `{bool is_valid=true; primitive_array<subsystem_node> nodes;
  primitive_array<subsystem_error> errors; primitive_array<primitive_string> initialization_order;
  primitive_array<subsystem_layer> initialization_layers;}` (`tachyon_entity.h:202-209`); descriptors primitive,
  backing stores allocated from `&pool` (see below), not from `g_allocator`/STL.
- `i64 validation_runs = 0;` (`:511`) — primitive.
- Method `release_validation()` (`:513-520`): zeroes the four `primitive_array` allocations then `pool.reset()`.
Singleton/global: Declaration (by value, not pointer): `extern subsystem_context g_subsystem;` (`tachyon_entity.h:528`).
Definition: `subsystem_context g_subsystem;` (`tachyon_entity.cpp:5`) — default-initialized at static init in that TU.
Comment (`tachyon_entity.h:523-527`) warns dynamic-init order across TUs is unordered, so a static-init-time
`subsystem_register` can touch it before its constructor runs.
Type supports per-instance use in signatures (`subsystem_lookup_name(const subsystem_context&, …)`
`tachyon_entity.h:688`; `subsystem_lookup_id_by_name(const subsystem_context&, …)` `:702`), but every internal helper
binds the global: `context = g_subsystem` at `:542,568,583,676`. Only one instance exists in tree.
Construction/init point: no explicit ctor/init function. Populated by `subsystem_register(name, dependencies)`
(`tachyon_entity.h:536-560`): appends to `records`/`ids` (mints id via `uuid_generate()`, `:549`), increments
`i_record_size`, invalidates cached validation. `subsystem_validate()` (`:581-595`) lazily runs the validator
with allocator `&context.pool` (`:590-591`) and caches into `validation`. `subsystem_reset()` (`:674-680`)
clears count + validation + pool.
Lifetime: static duration (the global value); embedded 64 KiB pool lives inside it; never explicitly destroyed.
Dependencies: explicitly designed to run before `library_context_init` "where `g_allocator` does not exist yet"
(`tachyon_entity.h:148-152`). Construction/validation need no `g_allocator`, no `g_logger`, no STL heap.
`subsystem_register` calls `uuid_generate()` (`:549`; on Linux libuuid, `tachyon_platform_linux.cpp:127-141`)
and traps via `TYON_PRIMITIVE_POSIT_GOOD` on empty name (`:541`).

**A3. `library_context`** — `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_internals.h:168-182`
(forward decl `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_library.h:137`)
Fields:
- `bool initialized = false;` (`:170`) — primitive.
- `i_allocator* global_allocator = nullptr;` (`:173`) — pointer.
- `std::mutex global_allocator_lock;` (`:174`) — STL mutex (inline, no heap alloc at construction).
- `std::mutex taint_allocator_lock;` (`:176`) — STL mutex.
- `logger default_logger;` (`:177`) — embedded value. `logger` (`tachyon_internals.h:57-78`):
  `i32 flushed_messages`; `tyon::string messages` (heap-backed lazy: `string{i64 size_; array<dynamic_span<char>> parts;}`,
  `tachyon_containers.h:1188-1194`); `array<log_entry> entries` (heap-backed lazy; `log_entry{e_log_entry; fstring category,message;
  time_date; source_location;}`, `tachyon_internals.h:43-53`); `bool console_output_enabled,string_output_enabled`;
  `i64 repeat_message_count,stdout_error_count,file_write_error_count`; `std::mutex write_lock`;
  `fstring log_filename = "latest.log"` (STL); `FILE* log_file = nullptr`.
- `raw_pointer null_read, null_write;` (`:178-179`) — primitive wrappers.
- `array<cmdline_argument> cmdline_arguments;` (`:180`) — heap-backed lazy;
  `cmdline_argument{fstring original,original_value,name; dynamic_primitive value; bool requires_value,is_value=false;}`
  (`tachyon_internals.h:153-161`).
- `entity_list<file> files;` (`:181`) — `entity_list{array<T> entities;}` (`tachyon_entity.h:100-105`), heap-backed lazy;
  `file{uid id; fstring name; fpath filename; buffer memory; i64 stream_readhead=0; bool file_exists,direct_write,file_loaded,status_loaded=false;}`
  (`tachyon_library.h:1688-1710`), where `fpath=std::filesystem::path` (`tachyon_code_helpers.h:147`, STL) and
  `buffer{raw_pointer; isize size,head,head_size;}` primitive (`tachyon_library.h:280-286`).
Singleton/global vs per-instance: Type is caller-owned/per-instance (aggregate, no user ctor in struct). The library holds
a borrowed pointer global `g_library` (see §B). In-tree instances are only in tests: `static tyon::library_context _library = {};`
(`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_library.cpp:20`), stack locals in `main`:
`tyon::library_context _library = {};` (`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_library.cpp:107`,
`tachyon_lib_tests_core.cpp:107`, `tachyon_lib_tests_cuda.cu:25`, `tachyon_lib_tests_cuda_dll.cu:25`,
`/local/repos/vmec_repo/vmec/external/tachyon_library/source/build_control/tachyon_lib_unity_tests.cpp:14`,
`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tests/unity_catch2_core.cpp:20`).
Construction/init point:
1. Value-initialize with `{}` at the caller site above (member initializers run; STL/array/string subobjects default-empty, no allocation).
2. `library_context_init(library_context* arg)` — decl `tachyon_internals.h:184-185`, def
   `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_library.cpp:876-927`:
   if `arg->initialized` → `fmt::print` + `TYON_BREAK()` (`:879-886`); `g_library = arg;` (:887);
   `g_program_epoch = time_now();` (:888); if `arg->global_allocator == nullptr` →
   `arg->global_allocator = new memory_system_allocator();` (:891, global `new`);
   `g_root_allocator = g_allocator = arg->global_allocator;` (:894-895); `g_allocator_lock = &arg->global_allocator_lock;` (:896);
   `g_logger = &arg->default_logger;` (:898); `fopen(log_filename,"w")` create/truncate + `fs::canonical` (:902-907);
   `g_little_endian = test_little_endian();` (:910); `g_null_read/g_null_write = malloc(1'000'000'000)` (:912-913);
   `platform_init();` (:916); `asset_machinery_init();` (:919); `arg->initialized = true;` (:926).
Lifetime: caller-owned. Library stores only borrowed pointers into it (`g_library`, `g_logger=&default_logger`,
`g_allocator_lock=&global_allocator_lock`, `g_root_allocator/g_allocator=global_allocator`). No freeing/owning by library in
tree; if a stack instance (test `main` locals) goes out of scope the globals dangle.
Dependencies: plain `{}` construction needs only STL default ctors (empty, no heap, no `g_*`). `library_context_init`
itself is the bootstrap for `g_allocator/g_root_allocator/g_allocator_lock/g_logger`: it allocates the root allocator via
global `new` and null pages via `malloc` (not `memory_allocate`, which would deref the still-null lock/allocator). After
`:894-898`, subsequent code (`platform_init`, `asset_machinery_init`, `TYON_LOGF` at `:906`) runs with allocator+logger up.

**A4. `thread_context`** — `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_threading.h:54-60`
(forward decl `tachyon_library.h:138`)
Fields:
- `uid id;` (`:56`) — primitive.
- `i_allocator* permanant = nullptr;` (`:57`, spelling as in source) — pointer.
- `i_allocator* scratch = nullptr;` (`:58`) — pointer.
- `tyon::thread_options options;` (`:59`) — embedded value; `thread_options{fstring short_name,name,description; i32
  scheduler_priority; i64 permanant_block_size,scratch_block_size;}` (`tachyon_threading.h:34-52`) — 3× STL `fstring`
  (heap-capable, copied in) + primitives.
Singleton/global vs per-instance: per-thread singleton via thread-local pointer `g_thread` (see §B), plus intended registry
`thread_subsystem{array<thread_context*> threads;}` (`tachyon_threading.h:62-65`) — heap-backed array of pointers, but its
global is never correctly defined/used (see §B).
Construction/init point: `thread_self_init(thread_options options)`
(`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_threading.cpp:36-62`):
- `g_allocator = g_root_allocator;` (`:38`)
- `TYON_LOGF("Initializing new thread '{}'", …)` (`:39`)
- `g_thread = memory_allocate<thread_context>(1);` (`:41`) — via `g_allocator`/`g_allocator_lock`
- `g_thread->options = options;` (`:42`); `g_thread->id = uuid_generate();` (`:44`); second `TYON_LOGF` (`:45`)
- `thread_self_name(options.short_name)` (`:47`); conditional `thread_self_background_priority()` (`:49-50`)
- block-size guards (`:52-55`)
- `g_thread->permanant = g_root_allocator;` (`:57`); `g_thread->scratch = new memory_stack_allocator{options.scratch_block_size};` (`:58`)
  followed by placement re-construction `new(g_thread->scratch) memory_stack_allocator(options.scratch_block_size);` (`:60`)
No call site for `thread_self_init` exists inside `tachyon_library/source` (declaration only at `tachyon_threading.h:73`);
downstream in-tree users assume it ran: `g_thread->scratch` in
`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_assets.cpp:36`,
`g_thread->scratch/permanant` in `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_config.cpp:8,15`.
Lifetime/destroy: `thread_destroy(thread_context* arg = g_thread)` — decl `tachyon_threading.h:75`, def
`tachyon_threading.cpp:64-74`: logs via `TYON_LOGF/TYON_LOG` (`:66-69`, needs `g_logger`), explicit dtors
`arg->scratch->~i_allocator();` (`:70`), `arg->permanant->~i_allocator();` (`:71`; note `permanant` aliases shared
`g_root_allocator`, `:57`), `arg->~thread_context();` (`:72`). It does not deallocate the `memory_allocate` storage, does
not `delete` scratch, and does not null `g_thread`. No call site in tree.
Dependencies: fully post-`library_context_init`. Requires `g_root_allocator` set (`:38,57`), `g_allocator_lock`+`g_allocator`
set for `memory_allocate` (`:41` via `tachyon_library.h:424-426`), `g_logger` up for `TYON_LOGF` (`:39,45`), and
`uuid_generate` (`:44`). On a new OS thread the thread-local `g_allocator`/`g_thread` start `nullptr` (defs §B), which is why
`:38` rebinds `g_allocator` first.

**A5. `command_context`** — `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_command.h:132-161`
Fields:
- `entity_list<command_property> properties_;` (`:134`) — heap-backed `array<command_property>` (duplicated by next field).
- `array<command_property> properties;` (`:135`) — heap-backed lazy.
- `array<fstring> command_string_queue;` (`:137`) — heap-backed lazy; elements STL `fstring`.
- `array<command_submitted> command_history;` (`:139`) — heap-backed lazy; `command_submitted{string name,flags,unprocessed;
  dynamic_primitive value{}; uid matched_command;}` (`:122-130`), `string` heap-backed lazy.
- `array<command> command_list;` (`:141`) — heap-backed lazy; `command{uid id; e_command type; fstring name; string
  description; array<fstring> aliases; generic_procedure<void(command*)> on_trigger; command_property property;
  bool triggered=false;}` (`:108-120`).
- `fstring line_contents;` (`:142`), `fstring line_contents_raw;` (`:143`), `fstring console_input;` (`:145`) — STL/heap strings.
- `i32 line_cursor=0, cursor_x=0, cursor_y=0;` (`:146-148`) — primitive.
- `i32 history_position=0;` (`:151`), `bool history_search_mode=false;` (`:152`), `bool console_input_mode=false;` (`:154`),
  `bool prev_console_output_enabled=true;` (`:156`) — primitive.
- `uid c_list;` (`:159`), `uid c_log_debug_break;` (`:160`) — primitive.
Singleton/global: Declaration: `extern command_context* g_command;` (`tachyon_command.h:179`). Definition:
`extern command_context* g_command = nullptr;` (`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_command.cpp:5`).
Construction/init: `command_init()` (`tachyon_command.cpp:16-45`): `g_command = memory_allocate<command_context>(1);` (`:18`);
null-check → `TYON_ERROR` + `return false` (`:19-22`); `g_command->command_string_queue.change_allocation(50);` (`:25`);
registers default commands "list"/"log_debug_break" via `command_add` → `c_list` (`:33`), `c_log_debug_break` (`:42`).
Not called by `library_context_init` (which calls only `platform_init` + `asset_machinery_init`,
`tachyon_library.cpp:916,919`); no in-tree call site besides its declaration (`tachyon_command.h:163`).
Lifetime: heap-via-`g_allocator` singleton; no destroy/free function in tree; consumers deref unchecked (e.g. `command_add`
at `tachyon_command.cpp:54`, console loop `:112-368`).
Dependencies: post-init only. Allocation needs `g_allocator`+`g_allocator_lock` (thread-local `g_allocator` must be bound —
main thread via `library_context_init:895` or new thread via `thread_self_init:38`/`push_allocator`); `change_allocation/
push_tail` on embedded `array`s fall back to `g_allocator` (`tachyon_containers.h:413`); failure path needs `g_logger`
(`TYON_ERROR`, `tachyon_command.cpp:20`). Default construction itself allocates nothing (empty `array`/`fstring` descriptors).

**A6. `linux_context`** — `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_platform_linux.h:9-12`
(whole header under `#if (REFLECTION_PLATFORM_LINUX)`, `:4`)
Fields: none — `struct linux_context { };` empty (`:10-12`).
Singleton/global: Declaration: `extern linux_context* g_linux;` (`tachyon_platform_linux.h:14`). Definition:
`extern linux_context* g_linux = nullptr;` (`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_platform_linux.cpp:23`);
whole file guarded `#if (REFLECTION_PLATFORM_LINUX)`, `:4`).
Construction/init: `platform_init()` (`tachyon_platform_linux.cpp:176-214`): `g_linux = memory_allocate<linux_context>(1);`
(`:179`), then termios/fcntl/`setvbuf` setup (`:181-213`). `platform_init` is called from `library_context_init`
(`tachyon_library.cpp:916`). Windows counterpart has no context struct/global:
`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_platform_windows.h` (11 lines, no `_context`) and Windows
`platform_init` (`tachyon_platform_windows.cpp:267-…`) performs console setup only.
Lifetime: heap-via-`g_allocator`, never freed in tree; no other reads of `g_linux` in tree (empty type).
Dependencies: `memory_allocate` needs `g_allocator`+`g_allocator_lock`, satisfied because `library_context_init` sets them
(`tachyon_library.cpp:894-896`) before calling `platform_init()` (`:916`). Same function logs via `TYON_ERROR` on termios
failure (`tachyon_platform_linux.cpp:185,198`), i.e. after `g_logger` is set (`tachyon_library.cpp:898`).

**B. All `extern g_*` globals in `tachyon_library/source`**

All are `namespace tyon`, static duration. `thread_local` only where noted. "Init point" = first non-default assignment;
several are also mutated later at call sites noted briefly.

| Global | Type | Declaration | Definition | Init point |
|---|---|---|---|---|
| `g_program_epoch` | `tyon::time_monotonic` (= `chrono::time_point<steady_clock>`, `tachyon_library.h:102`) | `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_library.h:182` | `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_library.cpp:12` `= time_now()` | static init `tachyon_library.cpp:12`; re-set in `library_context_init` `:888` |
| `g_little_endian` | `bool` | `tachyon_library.h:183` | `tachyon_library.cpp:13` `= true` | static init `:13`; re-set `g_little_endian = test_little_endian();` in `library_context_init` `:910` |
| `g_log_largest_category` | `i32` | `tachyon_library.h:184` | `tachyon_library.cpp:14` `= 0` | static init `:14`; mutated in logger write `tachyon_library.cpp:802-804` |
| `g_root_allocator` | `i_allocator*` | `tachyon_library.h:185` | `tachyon_library.cpp:15` `= nullptr` | `library_context_init` `tachyon_library.cpp:894` (`= arg->global_allocator`; allocator itself `new memory_system_allocator()` at `:891` if caller left it null) |
| `g_allocator` | `thread_local i_allocator*` | `tachyon_library.h:186` | `tachyon_library.cpp:16` `thread_local … = nullptr` | main thread `library_context_init` `:895`; each new thread `thread_self_init` `tachyon_threading.cpp:38`; scoped swap/restore in `push_allocator` (`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_allocators.h:17,19,24`) |
| `g_taint_allocator` | `memory_stack_allocator*` | `tachyon_library.h:187` | `tachyon_library.cpp:17` (no initializer → `nullptr`) | **never assigned in tree** (only commented-out uses `tachyon_library.cpp:1307-1334`) |
| `g_allocator_lock` | `std::mutex*` | `tachyon_library.h:189` | `tachyon_library.cpp:18` `= nullptr` | `library_context_init` `:896` (`= &arg->global_allocator_lock`, borrowed into caller's `library_context`); derefed unchecked by `memory_allocate` `tachyon_library.h:424` and `memory_allocate_raw` `tachyon_library.cpp:44` |
| `g_taint_allocator_lock` | `std::mutex` (value) | `tachyon_library.h:190` | `tachyon_library.cpp:19` `= {}` | static init `:19`; **never assigned thereafter** (assignment from `library_context.taint_allocator_lock` is commented out, `tachyon_library.cpp:897`) |
| `g_null_read` | `raw_pointer` | `tachyon_library.h:194` | `tachyon_library.cpp:21` (default, null data) | `library_context_init` `:912` `malloc(1'000'000'000)` |
| `g_null_write` | `raw_pointer` | `tachyon_library.h:195` | `tachyon_library.cpp:22` (default, null data) | `library_context_init` `:913` `malloc(1'000'000'000)` |
| `g_library` | `library_context*` | `tachyon_library.h:197` | `tachyon_library.cpp:24` `= nullptr` | `library_context_init` `:887` (`= arg`, caller-owned instance; library does not own/free it) |
| `g_logger` | `logger*` | `tachyon_library.h:198` | `tachyon_library.cpp:25` `= nullptr` | `library_context_init` `:898` (`= &arg->default_logger`, borrowed); consumed unchecked e.g. `logger_write_message(g_logger,…)` `tachyon_library.h:1728,1740,1750,1762` |
| `g_switch_logger` | `logger*` | `tachyon_library.h:200` | **no definition found in tree** (single grep hit is the declaration) | none; never assigned/referenced elsewhere in tree |
| `g_asset_stub` | `asset` (value) | `tachyon_library.h:201` | `tachyon_library.cpp:26` `= {}` | static init `:26`; returned as fallback `&g_asset_stub` at `tachyon_library.cpp:662` |
| `g_asset` | `asset_machine*` | `tachyon_library.h:202` | `tachyon_library.cpp:27` `= nullptr` | `asset_machinery_init()` `tachyon_library.cpp:566` (`memory_allocate<asset_machine>(1)`), called from `library_context_init` `:919` |
| `g_thread` | `thread_local thread_context*` | `tachyon_library.h:205` (no `TYON_API`) | `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_threading.cpp:6` `thread_local … = nullptr` | `thread_self_init` `tachyon_threading.cpp:41` (`memory_allocate<thread_context>(1)`) |
| `g_entity` | `entity_context*` | `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_entity.h:69` | `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_entity.cpp:4` `= new entity_context{}` | static/dynamic init at `tachyon_entity.cpp:4` (global `new`, independent of `g_allocator`) |
| `g_subsystem` | `subsystem_context` (value) | `tachyon_entity.h:528` | `tachyon_entity.cpp:5` (default-init) | static init `tachyon_entity.cpp:5`; populated later by `subsystem_register` `tachyon_entity.h:536` |
| `g_command` | `command_context*` | `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_command.h:179` | `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_command.cpp:5` `= nullptr` | `command_init()` `tachyon_command.cpp:18` (`memory_allocate<command_context>(1)`); **not** called by `library_context_init` |
| `g_linux` | `linux_context*` | `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_platform_linux.h:14` | `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_platform_linux.cpp:23` `= nullptr` | `platform_init()` `tachyon_platform_linux.cpp:179` (`memory_allocate<linux_context>(1)`), called from `library_context_init` `:916`; Linux only |
| `g_thread_subsystem` | `thread_subsystem*` | `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_threading.h:8` | **declared name has no definition** — the definition at `tachyon_threading.cpp:5` is spelled `g_thread_subystem` (missing `s`): `thread_subsystem* g_thread_subystem = nullptr;` | none for either spelling; never assigned/used elsewhere in tree |

Adjacent non-`g_*` extern excluded from the table: `TYON_API extern null_type null;` (`tachyon_library.h:204`, def `tachyon_library.cpp:29`).

Test-only global (not library): `g_tests_list` — `array<typed_procedure<void()>>`, declared `extern` and defined `{}` separately in each test TU:
`/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_library.cpp:9-10`,
`tests/tachyon_lib_tests_core.cpp:9-10`, `tests/tachyon_lib_tests_cuda.cu:6-7`, `tests/tachyon_lib_tests_cuda_dll.cu:12-13`,
`/local/repos/vmec_repo/vmec/external/tachyon_library/source/build_control/tachyon_lib_unity_tests.cpp:8-9`;
appended in `main` after `library_context_init` (`tests/tachyon_lib_tests_core.cpp:108`, `build_control/tachyon_lib_unity_tests.cpp:15`).

Init-order summary (facts from call sites above):
1. Static/dynamic init (unspecified cross-TU order): `g_program_epoch=time_now()` (`tachyon_library.cpp:12`), scalar defaults (`:13-19`),
   `g_asset_stub={}` (`:26`), `g_entity=new entity_context{}` (`tachyon_entity.cpp:4`), `g_subsystem` default
   (`tachyon_entity.cpp:5`), thread-local `g_allocator/g_thread = nullptr` (`tachyon_library.cpp:16`, `tachyon_threading.cpp:6`).
2. `library_context_init(caller_ctx)` (`tachyon_library.cpp:876-927`): binds `g_library`, creates/binds root allocator →
   `g_root_allocator/g_allocator` (main thread), `g_allocator_lock`, `g_logger`; sets `g_little_endian`, `g_null_*`; calls
   `platform_init()` (→ `g_linux` on Linux) and `asset_machinery_init()` (→ `g_asset`).
3. Per-thread `thread_self_init(opts)` (`tachyon_threading.cpp:36`): rebinds thread-local `g_allocator=g_root_allocator`,
   allocates `g_thread`.
4. Manual/optional `command_init()` (`tachyon_command.cpp:16`): allocates `g_command`; not invoked by step 2.

#### F. Current subsystem wiring (tachyon_entity.h, exhaustive internal call graph)

Shapes (`tachyon_entity.h:158-209`): `enum class e_subsystem_error : i32` (`none=0`, `any=1`, `unknown_subsystem`,
`self_dependency`, `cycle`, `duplicate_subsystem`, `storage_exhausted`); `subsystem_error{kind,i_subsystem,i_dependency}`;
`subsystem_record{name,dependencies}`; `subsystem_node{name,dependents,indegree}`; `subsystem_layer{i_subsystems}`;
`subsystem_validation{is_valid,nodes,errors,initialization_order,initialization_layers}`.

`subsystem_context` (`tachyon_entity.h:501-521`): `primitive_allocator<64*1024> pool` (:503), `records[64]` (:504),
`ids[64]` (:508), `i_record_size` (:509), `validation` (:510), `validation_runs` (:511), `release_validation()`
(:513-520: `change_allocation(0)`×4 on `validation.nodes/errors/initialization_order/initialization_layers` + `pool.reset()`).

`g_subsystem` extern (`tachyon_entity.h:528`, defined `tachyon_entity.cpp:5`):
- Declaration comment at `tachyon_entity.h:523-527` states it is `extern` because dynamic init across TUs is unordered
  and a static-init-time `subsystem_register` could touch it before its constructor runs.
- Internal callers bind it at `tachyon_entity.h:542` (register), `:568` (table), `:583` (validate), `:676` (reset).

`subsystem_register` (`tachyon_entity.h:535-560`): POSIT-traps on empty name (:540-541); returns `false` if
`i_record_size >= 64` (:543-544); stores record + `ids[i]=uuid_generate()` (:545-549); if `validation_runs > 0`,
`release_validation()` + `validation_runs=0` (:553-557); `i_record_size++` (:558); returns `true` (:559).

`subsystem_table` (`tachyon_entity.h:565-573`): span borrowing `records` with `size_=i_record_size` (:568-572).

`subsystem_validate` (`tachyon_entity.h:580-595`): cached; if `validation_runs==0` (:584):
`release_validation()` (:589), `validation = subsystem_validate_subsystems(&pool, subsystem_table())` (:590-591),
`validation_runs++` (:592); returns `validation` by ref (:594).

Substrate `subsystem_validate_subsystems` (`tachyon_entity.h:253-484`): Kahn over borrowed systems span (:247-252):
unique nodes (duplicate → `duplicate_subsystem` :279-284), resolve deps (unknown → `unknown_subsystem` :332-337;
self → `self_dependency` :342-347), reverse `dependents` + indegree (:349-364), layers/order (:367-466), leftover
`cycle` errors (:467-482). Storage exhaustion → `storage_exhausted` early return (e.g. :293-299, :357-363, :428-433).
Helpers: `subsystem_push_error` (:214-235; called :279,293,332,342,357,379,413,428,455,476),
`subsystem_name_match` (:240-245; called :272,311,325 + `subsystem_validate_self` :617,626,643). Only other hit tree-wide
is a comment at `/local/repos/vmec_repo/vmec/external/tachyon_library/source/tachyon_primitive_containers.h:618`.

`subsystem_validate_self` (`tachyon_entity.h:604-654`): `false` on empty (:607-608); `subsystem_validate()` (:609);
`false` if invalid (:610-611); index in `initialization_order` (:614-621); matching node; every direct dep (reverse
`dependents` edges :629-650) at earlier position else `false` (:647-648); `true` (:651) or `false` (:653).

`subsystem_validate_self_or_trap` (`tachyon_entity.h:660-668`): POSIT empty (:663-664); calls
`subsystem_validate_self` (:665); POSIT false (:666-667). Only other mention: doc comment `tachyon_entity.h:602`.

`subsystem_reset` (`tachyon_entity.h:673-680`): `i_record_size=0` (:677), `release_validation()` (:678),
`validation_runs=0` (:679).

`subsystem_lookup_name` / `subsystem_lookup_id_by_name` (`tachyon_entity.h:687-714`): take explicit
`const subsystem_context&` (:688, :702) — do not reference `g_subsystem`, do not call validation. Linear scans over
`ids`/`records`. (Contrast substrate `entity_lookup_name`/`entity_lookup_id_by_name` over `g_entity->names` at :123-146.)

Internal call graph (exhaustive within `tachyon_entity.h`):
```
subsystem_register ──────────► release_validation()        [if validation_runs>0, :555]
subsystem_table ─────────────► (reads g_subsystem)
subsystem_validate ──────────► release_validation()        [:589]
                               subsystem_table()           [:591]
                               subsystem_validate_subsystems(&pool, table) [:590-591]
subsystem_validate_subsystems ► subsystem_push_error(...)  [:279,293,332,342,357,379,413,428,455,476]
                               subsystem_name_match(...)   [:272,311,325]
subsystem_validate_self ─────► subsystem_validate()        [:609]
                               subsystem_name_match(...)   [:617,626,643]
subsystem_validate_self_or_trap ► subsystem_validate_self  [:665]
subsystem_reset ─────────────► release_validation()        [:678]
subsystem_lookup_name/id ────► (no calls; scans only)
release_validation ──────────► change_allocation(0) ×4, pool.reset() [:515-519]
```
Who-calls-whom: `release_validation` ← register (:555), validate (:589), reset (:678); `subsystem_table` ← validate
only (:591); `subsystem_validate_subsystems` ← validate only (:590); `subsystem_validate` ← validate_self only (:609);
`subsystem_validate_self` ← trap only (:665); `subsystem_register`, `subsystem_reset`,
`subsystem_validate_self_or_trap`, `subsystem_lookup_name`, `subsystem_lookup_id_by_name` ← **nothing inside
`tachyon_entity.h`**.

**Real callers outside the test: ZERO.** Tree-wide search (`/local/repos/vmec_repo/vmec/source`,
`tachyon_library/source`, `test`, `experiments`, `transient`, `vmec/tools`, `vmec/dependencies`,
`vmec/python_magik`, `vmec/data`, `Magik`, `Magik-GUI`, `vmec/external` as a whole): every production hit is only
`tachyon_entity.h`, `tachyon_entity.cpp`, AI test. In `vmec/source`, the only `subsystem` substring is an unrelated
description string at `/local/repos/vmec_repo/vmec/source/vmec_graphical.cpp:51`
(`.description = "GPU Orchestration, windowing and UI subsystems"`). AI test included into Catch2 unity build at
`source/tests/unity_catch2_core.cpp:54`. Non-code hits only in `ai/mallchad/` markdown (historical/superseded names).
Consequently in non-test builds the table is never populated (`i_record_size` stays `0`), and validation is never invoked.

**Invented spec in AI test** (`source/tests/ai_generated/entity_subsystem_order.cpp:17-24,29-48,60-72`; self-flagged at :11-12):
13 rows:
| # | name (line) | deps | span size |
|---|---|---|---|
| 1 | `"math"` (:60) | `{}` via 1-elem `"dummy"` array (:29) | 0 |
| 2 | `"allocators"` (:61) | `{"math"}` (:30) | 1 |
| 3 | `"g_library"` (:62) | `{"allocators"}` (:31) | 1 |
| 4 | `"g_thread"` (:63) | `{"g_library"}` (:32) | 1 |
| 5 | `"g_logger"` (:64) | `{"g_library"}` (:33) | 1 |
| 6 | `"entity"` (:65) | `{"g_library","containers"}` (:34-35) | 2 |
| 7 | `"linux"` (:66) | `{"g_logger","g_library"}` (:36-37) | 2 |
| 8 | `"container"` singular (:67) | `{"g_logger"}` (:38) | 1 |
| 9 | `"assets"` (:68) | `{"linux","windows","g_library"}` (:39-41) | 3 |
| 10 | `"vulkan"` (:69) | `{"linux","windows","sdl","containers","g_library"}` (:42-45) | 5 |
| 11 | `"windows"` (:70) | `{}` via dummy (:46) | 0 |
| 12 | `"sdl"` (:71) | `{}` via dummy (:47) | 0 |
| 13 | `"containers"` plural (:72) | `{}` via dummy (:48) | 0 |

Assertions: `initialization_order.size()==13` (:79), `initialization_layers.size()==6` (:80), `subsystem_validate_self`
for all 13 (:96-105), ordering `math < allocators < g_library < vulkan`, `assets < vulkan` (:108-111); bracketed by
`subsystem_reset()` (:25,:139). Exact-name note: `"container"` (singular) and `"containers"` (plural) are distinct rows;
`"entity"`/`"vulkan"` depend on plural; nothing depends on singular.

**`*_init` vs subsystem validation: none call it.** No `*_init` in LIB or VMEC source calls `subsystem_validate*`/
`subsystem_register`/`g_subsystem` (all hits are only `tachyon_entity.h/.cpp` + AI test). `subsystem_validate_self_or_trap`:
zero engine/library callers (grep hits: doc comment `tachyon_entity.h:602` + definition `:661` only). Same zero-caller
status for `subsystem_lookup_name`/`_id_by_name` (definitions only, `:688`, `:702`).

#### G. Correction (2026-12-16 ~20:03 UTC): extern paragraph above superseded

Section "Facts that constrain the design" item 2 and the "Init-order safety fix" recommendation in this file
describe `extern subsystem_context g_subsystem` as current. It is not: owner reverted to the function-local
static accessor `inline PROC g_subsystem() -> subsystem_context& { static subsystem_context context; return context; }`
(`tachyon_entity.h:527-531`, definition removed from `tachyon_entity.cpp`). Items above quoting `extern` (A2/B/F)
are the subagent snapshot of `HEAD` at survey time and are kept as the verbatim record; the current code is the
accessor. The `constinit` recommendation is moot.

### Tiny real order layer list (2026-12-16, corrected)

LIB + VMEC + ENG boot subsystems from call sites. Supersedes the
earlier 7-entry LIB-only sketch. Explicit edges (`->` = depends on):

```text
library  -> (root)
entity   -> (root)
platform -> library
assets   -> library, platform
globals  -> assets
thread   -> library
command  -> library, thread
sdl      -> command, thread
ui       -> sdl
vulkan   -> ui, sdl
```

```text
subsystem initialization order (10 entries):
  [0] library
  [1] entity
  [2] platform
  [3] assets
  [4] globals
  [5] thread
  [6] command
  [7] sdl
  [8] ui
  [9] vulkan
```

```text
layer 0: library, entity
layer 1: platform, thread
layer 2: assets, globals, command
layer 3: sdl
layer 4: ui
layer 5: vulkan
```

Edge sources: `platform_init` inside `library_context_init` after
allocator/logger (`tachyon_library.cpp:894-919`);
`asset_machinery_init` after platform (`:919`); `globals_init`
re-inits assets (`vmec_globals.cpp:73-75`); `thread_self_init` binds
`g_root_allocator` (`tachyon_threading.cpp:38`); `command_init` after
`thread_self_init` (`vmec_graphical.cpp:56-59`); SDL created inside
`render_init` (`tachyon_render.cpp:48-49`); `ui_init` then SDL window
then `vulkan_init` (`tachyon_render.cpp:126-135`). Excluded as dead:
`graphical_init` (empty stub), `acceleron_init`/`platform_opencl_init`
(no callers); per-object inits are not subsystems.

#### Naming wart: boot driver conflated with subsystem (2026-12-16)

`library_context_init` (`tachyon_library.cpp:876`) is both the `library`
subsystem and the boot driver: it sets up `g_allocator`/`g_logger`, then
calls `platform_init` (`:916`) and `asset_machinery_init` (`:919`).
Edges read `platform -> library`, `assets -> library` (needs-after),
while the call direction is the reverse (library calls platform/assets).
Correct but unhygienic: one name, two roles. Rename candidate for later:
split driver from subsystem (e.g. `library_boot`/`library_drive` drives,
`library` is the row), or rename the row to the thing actually depended
on. No action taken; noted at owner request.

#### Correction (2026-12-17): register takes constexpr primitive_string

`subsystem_register` previously took `(cstring, initializer_list<cstring>)`
(runtime strings). Corrected to `(primitive_string,
initializer_list<primitive_string>)` — `primitive_string` is constexpr
(`tachyon_primitive_containers.h:681`), `"..."_pstr` literal at `:754`.
Call sites use `_pstr`. Plain literals still convert via the constexpr
`primitive_string(cstring)` ctor. Whole-program existence/dup/cycle
validation remains runtime (validator); constexpr only guarantees the
name value itself is compile-time.
