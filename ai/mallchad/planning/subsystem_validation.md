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
