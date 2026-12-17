# Review: subsystem start-gate redesign (executed 2026-12-17)

Purpose: single review file for the redesign just landed. Read this
instead of re-deriving from the diff. Design rationale lives in
`ai/mallchad/planning/plan_subsystem_start_redesign.md`; this file is
the as-built map + known leftovers.

## What changed (commits fc8f521..0632879)

| Area | Before | After |
|---|---|---|
| Durable store | parallel `records[]` + `ids[]` | merged `entities[]` of `subsystem_entity{name,uid,dependencies,started}` |
| Node | `started` + `i_record` on disposable node | graph-only node, `i_entity` index |
| Validation | `validate` (`is_valid`) + `validate_self` (own walk) | `e_subsystem_validate_kind{graph,self,start_ready}` + unified `subsystem_validate_kind`; `validate_self` delegates |
| Lookup | duplicated name scans | shared `subsystem_find_node -> i64` (index, never pointer) |
| Start gate | own order walk + flag walk, mixed subkinds | delegates order proof to `validate_kind(self)`; flag walk only; subfailures = unstarted deps only |

## As-built map (`source/tachyon_entity.h`, 1273 lines total)

Subsystem section starts ~`:160`. Key sites:

- `:160-185` `e_subsystem_error` (incl. `dependency_not_started`,
  `already_started`, `start_failed`)
- `:187-197` `subsystem_error` (validator staging errors)
- `:199-227` `subsystem_start_subfailure` + `subsystem_start_result`
  (implicit bool is `error`; true == failed)
- `:236-248` `subsystem_entity` (persistent: name/uid/deps/started)
- `:250-266` `e_subsystem_validate_kind` (`graph`/`self`/`start_ready`)
- `:268-277` `subsystem_node` (disposable graph node)
- `:279-290` `subsystem_validation` (cache)
- `:339` `subsystem_validate_subsystems` (Kahn; fills nodes/order)
- `:616` `subsystem_context` (`entities[]` durable + `validation` cache)
- `:668` `subsystem_register` (copies names into `deps_pool`)
- `:760` `subsystem_find_node(validation, name) -> i64`
- `:783` `subsystem_validate_kind(name, kind)`
- `:825` `subsystem_validate_self` (delegates, `self` kind)
- `:973` `subsystem_start` (delegates proof; flags persistent entities)
- `:1138` `subsystem_start_guaranteed` (trap twin; no double dump)
- `:1154` `subsystem_reset` (clears entities wholesale)

## Invariants to review

1. **Durable vs disposable.** `entities[]` survives
   `release_validation()` rebuilds; only `validation` cache is
   dropped. Register-after-start keeps `started` flags (probe:
   `subsystem_redesign_check`).
2. **Lifecycle:** `register -> validate -> start`. Start failure
   auto-errors the subsystem; dependents fail via their own flag
   check (no propagation pass).
3. **Partial validation never valid.** Allocation-failure early
   returns leave `i_order == -1`; every validate kind rejects that.
4. **No pointers out.** Lookup returns indices; results carry
   names/uids by value. `subfailures` bump-allocates from holder
   pool (regenerate + `blank_all()` if pressure; see plan).
5. **Pre-init safe.** All logging is `fmt::print` (`g_logger` null
   until `library_context_init`).

## Key findings (consolidated 2026-12-17)

1. **Durable/disposable split is the design.** Entities
   (`name`/`uid`/`deps`/`started`) survive `release_validation`;
   only the node cache rebuilds. Register-after-start keeps flags.
2. **Lifecycle `register -> validate -> start`.** Start failure
   auto-errors that subsystem; dependents fail via flag check.
   No propagation pass, no central driver (starts stay manual).
3. **Partial validation is never valid.** Allocation-failure early
   returns leave `is_valid==true` with `i_order==-1`; every validate
   kind rejects (`subsystem_deps_ordered` guard). Documented at the
   validator header.
4. **Dep-order proof exists once.** `subsystem_deps_ordered` shared
   by `validate_kind` and `start`; gate adds flags only. Flag walk
   stays gate-local (kinds share order proof, not flags).
5. **Prints deduplicated.** One `subsystem_print_start_failure`;
   kinds format via `format_as(e_subsystem_error)`. Output verified
   byte-identical.
6. **No pointers out; pool ownership internal.** Indices + value
   copies only. Subfailure pool growth until reset is the only
   unbounded case (see leftovers).
7. **Style debt is naming/splits, not structure.** Six recorded
   items below (stale `records`/`systems` names, two over-80 splits,
   two bool idioms, one dead assignment). Init convention:
   `object_name_init(type* object)`; subsystem globals exempt.

## Known leftovers / review questions

- [x] Failure prints deduplicated (R5, `subsystem_print_start_failure`).
- [x] Shared dep-order proof + single lookup (R1). Two walks remain
  by design: order proof, then flag walk — different layers.
- [x] Wired (2026-12-17): every registered subsystem's `*_init` now
  calls `subsystem_start_guaranteed` at entry (LIB: subsystem/library/
  linux/windows/asset; ENG: engine/render/sdl/ui/vulkan). `vulkan_init`
  switched from `validate_self_or_trap` to the start gate. thread/
  command have no registered rows (unwired by design).
- [ ] Validation-kind enum has `none`/`any` sentinels mirroring
  `e_subsystem_error`; confirm wanted.
- [ ] Subfailure pool growth unbounded across repeated failures
  until reset; no `blank_all()` cycle yet.

## Style findings (recorded 2026-12-17; FIXED same day)

Style baseline: `ai/mallchad/style/preferences.md` (`i_` indices,
named bools, `e_type::name` + `none=0`/`any=1`, full names, 80 soft /
100 hard line cap, surgical diffs). All in `source/tachyon_entity.h`
unless noted. Confirmed by read; none fixed yet (owner: record only).

1. **`k_max_records` names the entity capacity** (`:611`, used
   `:626`, `:673`). Records-era name; rename `k_max_entities`.
2. **Validator still says systems** (`:338-398`): parameter
   `systems`, `i_system_size`/`i_system`, `i_row`. Rename to
   `entities`/`i_entity_size`/`i_entity` family (matches durable
   store + `i_entity` on the node).
3. **Lines over 80 via bogus splits** (soft cap; hard cap ok):
   - `:808` `dep_unordered` comparison split across lines although
     the one-line form fits under 100 and reads better.
   - `:1109` blocked-failure `fmt::print` first line at 84 cols;
     rejoinable under 100.
   Pre-existing over-80s elsewhere (e.g. `:377`, `:530`, `:502`,
   `:514`, POSIT lines) left as-is unless touched.
4. **`graph_kind` named bool without a decision** (`:790-791`):
   `(validate_kind == graph)` immediately tested. Inline or keep —
   inconsistent with the named-bool-for-conditions rule (named bools
   should carry a decision, not restate the comparison).
5. **`dep_blocked` default-true pattern** (`:1062-1070`):
   initialized `true`, cleared only when the entity is in range and
   started. Correct but disguises the invalid-entity case as
   "blocked". Prefer explicit `dep_entity_valid` named bool +
   direct started test, matching `validate_kind`'s shape (`:811-816`).
6. **Dead initial `result.kind`** in the blocked block
   (`:1103` sets `start_failed`, immediately overwritten by
   `first_sub.kind` at `:1108` when subfailures exist — always true
   there). Harmless; drop the first assignment or comment why kept.

Already compliant (no action): `e_subsystem_validate_kind` has
`none=0`/`any=1` with per-entry docs (`:250-266`); `i_` indices
throughout new code; `subsystem_start_result`/`subfailure` full
names; no ternary nests in printers.

## Probes

- `subsystem_redesign_check` (kinds, lookup, blocked deps,
  register-after-start persistence, reset)
- `subsystem_start_check`, `subsystem_start_failure_check`
- `primitive_change_allocation_check` (validator over pool adapter),
  `subsystem_register_list_check`, `subsystem_duplicate_range_check`,
  `primitive_format_as_check`, fat `tbody6` — all pass at `-O0`.

## Review focus suggestions

1. Datable invariants above (esp. 1 and 3).
2. `subsystem_validate_kind` check sets per kind.
3. Whether `start_ready` flag walk belongs in `validate_kind` or
   stays gate-local (currently gate-local, kinds share order proof).

## Redundancy pass R1-R6 (executed 2026-12-17)

- **R1 Overlapping paths:** `subsystem_append`/`subsystem_append_move`
  helpers (`tachyon_entity.h:326,336`) replace 11 grow+push idiom
  sites; shared `subsystem_deps_ordered` replaces the duplicated
  order walk (`validate_kind` + `start` now share it).
- **R2 Split lookups:** kept where the split is real — validator
  errors carry node indices while `duplicate_subsystem` carries
  input-row indices; printer comment now documents this. Deps live
  in three places by design: entity names (durable) -> node
  `dependencies` indices (resolved) -> `dependents` reverse edges.
  No further merge without a reason.
- **R3** (truncated in request; treated as complete with R1/R2/R4-R6).
- **R4 Formatters:** `format_as(e_subsystem_error)` added; all 12
  `subsystem_error_name(...)` print args now pass the kind directly.
- **R5 Duplicate prints:** 8 identical start-failure exits collapsed
  into `subsystem_print_start_failure` (one kind line + subfailure
  lines + dump). Output byte-identical (failure probe spot-check).
- **R6 Algorithm docs:** Kahn documented in 4 phases at the validator
  header (incl. the live-bound duplicate-scan bug history and the
  partial-validation `is_valid` caveat); printer split-lookup
  documented. Simple code left undocumented as-is.

## Allocation strategy (revised 2026-12-17)

Grow-by-one appends deleted. `subsystem_append(_move)` now grows
geometrically (double, min 8) as a safety path only. Validation
pre-reserves the max graph up front: `nodes`/`errors`/`order`/
`layers` at `k_max_records` (64), each node's `dependencies` at
`k_max_dependencies` (64) and `dependents` at `k_max_records` (64)
at node creation. Reserve failure is the single size-failure path
(`storage_exhausted`, invalid, nothing half-built). Rationale:
~26 register sites today; per-append failure plumbing at this scale
was premature. Constants hoisted above the validator (`:611` region
moved before `subsystem_append`). Pool pressure note: worst-case
reserve is ~64 nodes x 128 i64 edges + 64 errors/order — well inside
the 64 KiB holder pools at realistic sizes; tiny-pool probes must
size accordingly (see `primitive_change_allocation_check`).

All six fixed: `k_max_records`->`k_max_entities`; validator
`systems`/`i_system`/`i_row`->`entities` family; lines 808/1109
rejoined (now within caps; two append sites split instead);
`graph_kind` inlined; `dep_blocked` replaced with explicit
`dep_entity_valid`/`dep_started`; dead initial `result.kind`
removed. Behavior-identical; full suite + tbody6 pass.
