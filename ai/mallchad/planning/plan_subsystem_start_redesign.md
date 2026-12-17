# Subsystem start-gate redesign

Date: 2026-12-17. Status: EXECUTED (same day). Owner decisions:
persistent entity = merged `subsystem_entity` struct; validation =
public `e_subsystem_validate_kind` + unified `subsystem_validate_kind`;
result = shrunken `subsystem_start_result` kept. Option B implemented;
Option D dropped. Revised same day per owner corrections (persistent
store, validity split, register->validate->start order, drop central
driver).

## Glossary

- **Validator** (`subsystem_validate_subsystems`, `tachyon_entity.h:314`):
  the one Kahn pass. Builds fat nodes, resolves deps, emits
  `initialization_order`/`initialization_layers`/`errors`.
- **Self-serve** (`subsystem_validate_self`, `:738`): per-name proof
  that a node's resolved deps sit before it in `initialization_order`.
- **Start gate** (`subsystem_start`, `:903`; trapping twin
  `subsystem_start_guaranteed`, `:1051`): runtime announcement that a
  subsystem is starting; proves graph valid + direct deps ordered and
  `started`, then sets `nodes[i].started`. Returns
  `subsystem_start_result` (implicit `bool` is `error`).
- **Fat node** (`subsystem_node`, `:242`): `name`, `dependents`,
  `dependencies` (resolved indices), `indegree`, `i_record`, `i_order`,
  `started`.
- **Persistent subsystem entity** (proposed, see section): durable
  per-subsystem record that survives graph invalidation. Holds
  name/uid/deps plus runtime state.
- **Validation kind** (proposed): caller-selected strictness for a
  validate/start call (graph-only vs start-ready).

## Problem (owner finding: "very low taste")

`subsystem_start` re-derives what the validator already proved, plus
runtime-flag bookkeeping the validator knows nothing about:

1. **Graph re-proof.** `subsystem_start` calls `subsystem_validate()`
   (cached; cheap after first run) and re-checks `is_valid`. Acceptable,
   but then it *also* re-walks every direct dep comparing `i_order`.
   That order check is exactly `subsystem_validate_self`'s job — and on
   a *complete* valid graph it can never fail (Kahn only emits deps
   before dependents). Caveat: several validator allocation paths
   return early without clearing `is_valid` (e.g. `:351`, `:478`),
   leaving `is_valid==true` with `i_order==-1`; there the order check
   is the guard. So: dead on complete graphs, load-bearing on partial
   ones. Keep it in `validate_self`; `start` should not duplicate it.
2. **Two notions of "ready".** Graph order (static, validator-owned)
   vs. runtime `started` flags (dynamic, start-owned). `subsystem_start`
   conflates them in one walk, so readers can't tell which layer a
   rejection came from. `subfailures` mixes both (`start_failed` for
   out-of-order, `dependency_not_started` for flag).
3. **Duplicate lookup walks.** Name->node scan repeats `validate_self`'s
   scan. (Uid fetch via `i_record` is O(1) indexing into `ids[]`, not a
   walk; fine as-is.) Each scan is small, but the function reads as a
   second validator glued to a flag setter.
4. **Result struct mirrors the graph.** `subsystem_start_result` +
   `subsystem_start_subfailure` re-package node names/kinds the nodes
   already carry. The struct exists because the gate walks deps itself;
   if the walk goes away, most of the struct goes with it.
5. **Logging/dump ownership.** Failure printing (kind line, subfailure
   lines, validation-order dump via `subsystem_print_validation_order`)
   lives inline in the gate. The dump is now in `subsystem_start`
   itself; the guaranteed twin only adds the trap. Printing policy
   belongs with the reporting path, not the state transition.
6. **Start state dies on invalidation (owner correction 1).** Flags
   live on cached `validation.nodes`. Any late `subsystem_register`
   invalidates the cache (`:686-689` -> `release_validation()`
   `:608-615`) and the rebuild creates fresh nodes with
   `started=false`: start `sdl`, register anything, start `vulkan` ->
   spurious failure (or double-start allowed). Runtime state must not
   live on disposable graph nodes. See *Persistent entity* below.
7. **Validity is underspecified (owner correction 2).** One `is_valid`
   bool conflates distinct outcomes: graph structurally sound but a
   dep unstarted (fine for `validate_graph`, wrong for `start`); graph
   fine but a dep unresolved (wrong for both, different kind); partial
   validation from allocation failure (see 1). `start` on unresolved/
   unstarted deps is automatically wrong for that subsystem and then
   fails all its child dependents transitively — but `validate` asked
   on the same node is a different question with a different error.
   Validity needs kinds (see *Validation kinds* below), selected by
   the caller.

## Persistent entity (owner correction 1)

Either data needed across invalidation lives in a persistent store,
or it is copied through invalidation. Practically there will be a
persistent subsystem entity regardless: future per-system state and
attributes (e.g. `performance_degraded`) need a durable home.

Shape: the existing holder already splits durable vs disposable —
`records[]` + `ids[]` + `deps_pool` (durable; reset only by
`subsystem_reset`) vs `validation` cache (disposable). The persistent
entity extends the durable side, e.g. `subsystem_entity` parallel to
`records`/`ids`:

```text
subsystem_entity {
    name, uid, dependencies (names, durable pool)   // = record+id today
    started: bool                                   // moves off the node
    ... future attributes
}
```

The fat node then references the entity by index (`i_record` already
does this) and validation rebuilds indices/order around it without
touching state. `started` reads/writes go through the entity; the
node carries only graph data (deps indices, indegree, i_order,
dependents). Register-after-start then works: new nodes resolve
against entities whose flags persist.

Open sub-decisions:

- Merge `records`/`ids` into the entity struct, or keep parallel
  arrays + add `started[]` durable array? (Parallel is less churn;
  one struct is cleaner long-term.)
- Copy-through alternative: snapshot `started[]` by `i_record` before
  `release_validation()`, restore after rebuild. Equivalent outcome,
  two code sites to keep in sync; persistent store preferred.

## Validation kinds (owner correction 2)

Proposed `e_subsystem_validate_kind` argument (name TBD):

- `graph` — structural only: names resolve, no duplicates, acyclic,
  complete order exists. (Today's `subsystem_validate` `is_valid`.)
- `self` — graph + this node's deps ordered before it
  (`subsystem_validate_self` today).
- `start_ready` — self + every direct dep `started` on its persistent
  entity. (`subsystem_start`'s gate today, minus the duplicated
  order walk.)

Termination kinds stay in `errors`/`subfailures` as today
(`unknown_subsystem`, `cycle`, `duplicate_subsystem`,
`storage_exhausted`, `dependency_not_started`, `already_started`,
`start_failed`). The kind argument selects which checks run; it does
not add new error kinds. Partial validation (allocation failure,
`i_order==-1`) must report as its own outcome under every kind —
never as graph-valid (see problem 1 caveat).

Propagation rule (owner correction 3): anything wrong on `start`
for a subsystem auto-errors that subsystem, which then fails all
child dependents (their `start_ready` check sees an unstarted dep).
No separate propagation pass needed; the flag check *is* propagation.

## Lifecycle order (owner correction 3)

`register -> validate -> start`. Registration completes (static
initializers), validation runs once (cached), starts announce in
dependency order. Anything wrong at `start` is an auto-error for
that subsystem (result struct + log + dump), failing dependents
transitively via the flag check. Register-after-validate is legal
but invalidates the cache; persistent-entity flags survive it
(problem 6 fix). Register-after-start likewise legal under the
persistent store; without it, it must POSIT.

## What the gate actually needs (minimal contract)

Runtime start has exactly one new fact the validator cannot know:
**has each direct dependency already announced its start?**
Everything else (valid graph, deps ordered, names resolve) is
validator/`validate_self` territory.

Proposed slim contract:

- `subsystem_start(name)`:
  1. `subsystem_validate()` — populate the cache (must precede any
     node lookup).
  2. Find node by name (`subsystem_find_node` -> `i64` index, never a
     pointer: pointers dangle across cache rebuilds). Unknown ->
     `unknown_subsystem` (keep distinct; do not umbrella).
  3. `start_ready` proof on that node: deps ordered (delegated to
     the shared proof, below) + every direct dep `started` on its
     persistent entity. Reject if already started (double-start) or
     any dep unstarted. Collect **all** unstarted direct deps.
  4. Set entity `started = true`; log.
- Result keeps: `error`, main `kind`, subsystem name/uid, and the
  unstarted-dep list (name + uid). Drops: out-of-order subkind
  (`start_failed` subfailures) — unreachable once the shared proof
  passes on a complete graph; partial-validation guard stays in
  `validate_self`, not duplicated here.
- Ownership (owner correction 4): irrelevant externally — no pointers
  are handed out. `subfailures` may bump-allocate from the holder
  pool; if pool pressure matters, regenerate into temporary storage
  (e.g. stack `primitive_allocator`) and `blank_all()` afterwards.
  Dangling only matters *within* the subsystem functions themselves
  (result must not outlive a cache rebuild while still being read).

## Options

### Option A — Gate = validate_self + flag check (surgical)

Keep both functions; delete the `i_order` re-check loop from
`subsystem_start`; deps loop checks `started` only (via persistent
entity). `validate_self` stays the single graph proof.

- Pros: smallest diff; preserves `subsystem_start_result` shape
  (minus dead subkind); no API break.
- Cons: still two name->node scans (validate_self's, start's); still
  two walks over `dependencies` (order walk + flag walk). Acceptable:
  they prove different layers (problem 2); merging them re-conflates.

### Option B — One internal node lookup + proof combinator (preferred)

Extract `subsystem_find_node(name) -> i64` (index, not pointer) used
by both `validate_self` and `start`; `validate_self` becomes
find + dep-order walk. `subsystem_start` becomes find (once) +
`validate_self`-equivalent order check on the same node + flag check
on persistent entities. No second scan anywhere.

- Pros: single lookup; graph proof and flag check visibly separate
  steps; result struct shrinks to flag failures only.
- Cons: touches `validate_self` (well-tested; needs probe re-run).
  Note: "single dep walk" only holds if order+flag checks merge into
  one loop over `dependencies`; if kept as two loops (recommended for
  layer clarity), the win is the single lookup, not a single walk.

### Option C — Delete the gate; validator owns order, init owns flags

`subsystem_start` shrinks to a flag setter (`mark_started(name)`);
callers compose `validate_self_or_trap(name)` + `mark_started(name)`
in each `*_init`. No result struct (bool or void + trap twin).

- Pros: zero duplication; validator is the only proof.
- Cons: callers can forget the validate half (the failure this whole
  surface exists to prevent); loses per-dep subfailure reporting.

### Option D — dropped (owner correction 5)

A central driver owning all starts was considered and rejected:
starting is a manual process left to the consumer, who may have
complicated inter-boot rituals the library cannot understand.
Records carry no init callback (`subsystem_record` is name+deps
only), so Option D would also have needed a dispatch table the
library would then own. Not pursued.

## Recommendation

Option B now (surgical dedup, no API break) on top of the persistent
entity store, with validation kinds selecting strictness. Option C
rejected: composing two calls at every `*_init` re-creates the
forgot-the-gate bug.

## Logging/dump policy (applies to any option)

- `subsystem_start` logs success and failure (fmt::print; pre-init
  safe). Failure also prints errors + order — one dump site, at the
  single failure exit, not per-branch.
- `subsystem_start_guaranteed` adds only the trap.
- `subsystem_validate_self_or_trap` unchanged.

## Decision needed

- A vs B (B recommended).
- Keep `subsystem_start_result` (shrunken) vs bool-only (Option C
  flavor on top of B).
- Persistent entity shape: merge records/ids vs parallel arrays.
- Validation-kind enum name and exact check sets per kind.
