# Command property system (`tachyon_command`)

Date: 2026-12-17. Status: SCAFFOLD EXECUTED (2026-12-18, thin
pass; see "Scaffold status" below). Lives under the
`tachyon.command` subsystem (row already registered externally).
Owner decisions (2026-12-17): binding = owned value + callback;
registry = separate property table, auto-created console command;
reference = uid primary, string name alias; v1 types = scalars +
string (`e_primitive` minus `pointer_`/`tyon_string`).

Owner flow statement (2026-12-18): the intended lifecycle is
`write -> update -> serialize -> thread synchronization ->
functor report`. GUI/property management is the motivating
consumer: updating code with a specified type is currently
completely undefined, as are type meaning to consumers and the
writer/consumer flow. The generic core (`dynamic_visit` /
`dynamic_get<T>` on `dynamic_primitive`) is retained for
type-agnostic GUI consumers even with no callers yet.

One-line goal: named, serialized variables settable/gettable from the
console and from API by id or name, without each owner hand-writing
a `command` + `on_trigger` lambda.

## Current state (verified 2026-12-17)

- `command_property` (`tachyon_command.h:93-99`) is
  `{ uid id; e_primitive value_type; dynamic_primitive value;
  pointer<byte> custom_data; }` — an *owned copy*, embedded 1:1
  inside `command` (`:116`). No binding to a real variable.
- `command_context` has both `entity_list<command_property>
  properties_` and `array<command_property> properties`
  (`:134-135`); neither is ever read or written anywhere in LIB/ENG.
  Dead declarations.
- `command_property_user` (`:101-105`) is an empty struct with an
  owner TODO ("local consumer binding for referencing a bound
  property? idk"). Unused.
- Console handling (`command_proccess_commands`,
  `tachyon_command.cpp:335-359`): property command with no arg
  prints `to_string(property.value)`; with arg sets
  `property.value = dynamic_primitive_from_string(value_type, arg)`;
  then calls `cmd->on_trigger(cmd)` unconditionally. Binding to the
  real variable is therefore the owner's `on_trigger` lambda:
  - `tachyon_ui.cpp:953-958`: `debug_test_text` copies
    `arg->property.value.get_string().value` into `text_widget`
    inside the lambda (and overwrites `c_log_debug_break` with its
    own id — copy-paste bug, out of scope here).
  - `log_debug_break` (`tachyon_command.cpp:35-42`): no
    `on_trigger`, no getter anywhere; its value is write-only dead.
- There is no API surface: no get/set by id or name, no
  registration function. Callers build a `command` aggregate and
  call `command_add` (`:165`), which mints the uid and appends.
- `command_init` (`tachyon_command.cpp:16-45`) has no
  `subsystem_start_guaranteed` call. `tachyon.command` has no
  `subsystem_register` row anywhere (survey fact, 2026-12-16):
  `command_init` is called from VMEC/ENG binaries directly.
- Serialization substrate already exists and is reused as-is:
  `e_primitive` + `dynamic_primitive` (`tachyon_internals.h:80-151`),
  `dynamic_primitive_from_string` / `to_string` /
  `string_to_i64` / `string_to_f64` (`tachyon_library.cpp:936-1300`
  era). Quirks to respect, not fix here: parse failures return a
  default `none` value silently; `boolean_` parses via `stoll`
  (so `true` fails); `character_` takes `arg[0]` unchecked;
  `pointer_` traps. `config_option` (`tachyon_config.h:6-11`) is
  the same name/value/type triple for files — related, not merged
  in v1.

## Design

### Record (revised `command_property`, same header/struct name)

Reusable fields keep their names (`id`, `value_type`, `value`,
`custom_data`). Changed/added, all in `tachyon_command.h`:

- `fstring name` — canonical name (console token + API name lookup).
  Today the name lives only on `command`; the property needs its
  own because the registry is keyed independently of `command_list`.
- `string description` — mirrors `command::description` so the
  auto-created command can carry it. (Optional in v1 register call;
  empty allowed.)
- `array<fstring> aliases` — same rationale; console lookup matches
  name or alias.
- `generic_procedure<void( command_property* )> on_change` — the
  sync hook replacing hand-written `command::on_trigger` for
  properties. Fired after any successful set (console or API),
  never on get, never on failed parse. Empty = value-only property
  (still fully usable via API/console get/set).
- `custom_data` stays `pointer<byte>`, reserved: v1 does not write
  it. Vectors/compound types are a v2 concern via `custom_data` or
  new `e_primitive` entries.

`value` remains the single source of truth. The owner's real
variable is synced inside `on_change`; there is deliberately no
bound-pointer mode (owner decision: owned + callback). Reading the
owner variable on get is the owner's job if it diverges — v1 does
not pull.

### Registry

`command_context::properties_` and `properties` collapse to one
table (drop the unused `entity_list` duplicate; see Migration).
New single table: `array<command_property> properties` holding
owned copies (fully constructed records; `command_add` already
copies the aggregate the same way). One table, one lookup path —
the subsystem precedent (one input/table/validator/output) applies.

Register function (mirrors `command_add` shape):

```cpp
PROC command_property_register(
    fstring name,
    e_primitive value_type,
    dynamic_primitive initial_value,
    generic_procedure<void( command_property* )> on_change = {}
) -> uid;
```

Rules:

- Empty name, `value_type` `none`/`any`/`pointer_`, or a type
  mismatch between `value_type` and `initial_value.type`
  (mismatch allowed only when initial is default `none` — then
  initial adopts `value_type` with a zero/default payload) →
  log error, return default `uid{}` (invalid). Matches
  `command_add`'s reject-and-return-invalid-uid style.
- Duplicate canonical name (or alias colliding with an existing
  name/alias) → reject, invalid uid. Names are the console
  namespace; ambiguity there is a hard error, not first-wins.
- On success: mint `id`, append record, then auto-create the
  console command: `e_command::property`, same name/aliases/
  description, `on_trigger` = internal forwarder that calls
  `command_property_set(&property, parsed)` path (see below).
  The forwarder must not re-parse: console processing already
  sets `cmd->property.value`; for property commands whose
  `command::property` is now a *view* (see Migration), the
  forwarder resolves the registry record by the command's
  property id and applies the already-parsed value through the
  single set path.
- Returns the property `uid`. This is the API handle: store it,
  pass it back for get/set. Name lookup is for console + ad-hoc
  API.

### API surface (all in `tachyon_command.h`, impl in `.cpp`)

```cpp
/* By id (primary) */
PROC command_property_get( uid id ) -> monad<dynamic_primitive>;
PROC command_property_set( uid id, dynamic_primitive value ) -> fresult;

/* By name or alias */
PROC command_property_get_by_name( fstring name ) -> monad<dynamic_primitive>;
PROC command_property_set_by_name( fstring name, dynamic_primitive value ) -> fresult;

/* Typed convenience (parse from string, same rules as console) */
PROC command_property_set_text( uid id, fstring text ) -> fresult;
PROC command_property_text( uid id ) -> fstring; /* to_string of current value */
```

Semantics:

- Unknown id/name (incl. empty name, invalid uid) → `fresult`
  false / empty monad. No trap: console typos and stale handles
  are runtime facts, not invariant violations.
- Type mismatch on set (`value.type != record.value_type`, with
  `none` never accepted) → false, value unchanged, `on_change`
  not fired. No implicit conversion in v1 (`integer_` → `float_`
  is the owner's explicit choice via `set_text`).
- Successful set: assign `value`, mark `command::triggered`-style
  state on the auto command, fire `on_change(record)`. `on_change`
  runs synchronously on the caller's thread (console thread for
  console sets). Re-entrancy (callback setting other properties)
  is allowed; setting itself is not special-cased.
- `set_text`: parse via `dynamic_primitive_from_string` against
  the record's type. Parse failure currently yields a `none`
  value silently (see Current state) — detect `result.type ==
  none` (or type mismatch) and reject without touching the
  record. This is the one place v1 adds a guard the substrate
  lacks; do not "fix" the substrate in this plan.
- `monad<...>` return mirrors existing getters
  (`dynamic_primitive::get_integer()` etc., `fresult` for bool).

Lookup: linear scan over `properties` by `id`, then by
name/alias. Matches `entity_search_name_array` precedent
(`tachyon_entity.h:1276-1280`) and the table scale (dozens of
rows). No hash map in v1.

### Console path

`command_proccess_commands` property branch changes minimally:

1. Resolve command as today (`entity_search_name_array`).
2. Get: print `command_property_text(property_id)` (name shown
   from the record, not `parts[0]`).
3. Set: `command_property_set_text(property_id, parts[1])`;
   log outcome (today it logs unconditionally).
4. `cmd->on_trigger(cmd)` stays for `execute` commands; for
   property commands the auto-forwarder is now redundant if the
   branch calls the API directly — keep exactly one path: the
   branch calls the API, and the auto command's `on_trigger` is
   left empty. (Decision recorded here to avoid double-fire;
   revisit only if a property command is ever invoked from
   somewhere other than this branch.)

Extra args (`parts.size() > 2`) remain ignored in v1 (today's
behavior); tokenization itself is out of scope.

### Wiring

- `command_init`: add
  `subsystem_start_guaranteed( "tachyon.command"_pstr );` at entry,
  per the 2026-12-17 wiring pattern for every registered `*_init`.
  Requires registering the row first (below) — otherwise the gate
  traps `unknown_subsystem` permanently.
- Registration: add a `tachyon.command` row next to `command_init`
  (static in `tachyon_command.cpp`, `_register_subsystem_N` form),
  deps = `{ "tachyon.library"_pstr, "tachyon.thread"_pstr }`
  (per the 2026-12-16 tiny real order; `thread`/`command` rows do
  not exist yet — registering `tachyon.command` with a dep on a
  nonexistent `tachyon.thread` makes the *graph* invalid
  (`unknown_dependency`) for every validator consumer. So either
  dep = library only in v1, or register `tachyon.thread` too.
  **Open point**, see Questions.)
- Default property `log_debug_break`: migrate to
  `command_property_register( "log_debug_break", integer_, 0 )`
  in `command_init`; drop its hand-built `command` aggregate.
  Its `uid` field (`c_log_debug_break`) now holds the *property*
  id (same value the auto command carries).
- `command_property_user` (empty TODO struct): either define it
  as the consumer handle `{ uid property_id; }` with
  get/set pass-throughs, or delete it. Recommendation: delete in
  v1 — `uid` already is the handle; a wrapper struct adds a
  second identity. If deleted, note it in the action log.

## Migration

Incremental, surgical — no full rewrite of `tachyon_command.*`:

1. Header: revise `command_property` fields (add name/description/
   aliases/`on_change`); delete `command_property_user`; collapse
   `properties_`/`properties` to one `properties` table.
2. `command` struct: `command_property property` embedded copy →
   replace with `uid property_id` (invalid for `execute`
   commands). The embedded copy is the dual-truth bug this design
   removes: today console writes `cmd->property.value` and the
   owner reads it in `on_trigger`; after migration the registry
   record is the only value. Callers touching
   `cmd->property.value` (the UI lambda) move to reading the
   record via the `on_change` argument.
3. Impl: register/get/set/set_text/text + lookup helpers in
   `tachyon_command.cpp`; console branch rewired to the API;
   `command_init` defaults migrated.
4. ENG call site `tachyon_ui.cpp:948-959` (`debug_test_text`):
   convert to `command_property_register` with `on_change` doing
   the `text_widget->text.text` assignment; fix the
   `c_log_debug_break` overwrite while there (stopgap: assign to
   a ui-local uid or discard).
5. `BUILD.bazel` unchanged (same two files; header already listed
   at `:27`, cpp at `:59`).

Behavior preserved: `list` command, history, `execute` commands,
`command_add` signature. `command_add` callers passing
`e_command::property` by hand (none after step 4) would silently
get an invalid `property_id` — guard: `command_add` rejects
`property` type with log error ("use command_property_register")
since a hand-built property command has no registry record.

## Verification

No `bazel` in this env (standing constraint: `bazel: not found`).
Verify with targeted `g++ -std=c++20 -O0 -I.` probes under
`/tmp/opencode/`, following the subsystem probe pattern, linking
the needed LIB `.cpp`s (stub `uuid_generate`/`g_logger` if not
linking `tachyon_library.cpp`):

- register/get/set by uid and by name+alias; duplicate-name
  reject; empty name reject; `none`/`any`/`pointer_` type reject;
  type-mismatch set leaves value unchanged and does not fire
  `on_change`; unknown id/name returns false/empty monad.
- `set_text` round-trips: `integer_` `"42"`, `float_` `"1.5"`,
  `boolean_` `"1"`/`"0"` (note: `"true"` must reject in v1 —
  substrate parses via `stoll`), `character_`, `string_`;
  garbage text rejects and preserves old value.
- `on_change` fires exactly once per successful set (console
  path included), zero times on get/reject.
- Console-path probe: push `"my_prop 42"` / `"my_prop"` through
  `command_string_queue` + `command_proccess_commands()`; assert
  record value and callback sync.
- Regression: full prior probe suite still passes; `list` command
  still registers and triggers.

Editor/vmec binary rebuild remains owner-machine verification
(standing note).

## Scaffold status (executed 2026-12-18)

Implemented (thin pass, probe-verified):
- Record revised in `tachyon_command.h` (`name`, `on_change`;
  description/aliases NOT yet on the record); `command_property_user`
  and `properties_` deleted; single `array<command_property>`
  registry; `command.property` -> `uid property_id`.
- One assign path: `command_property_set(uid, dynamic_primitive)`
  (type implied by `dynamic_primitive` assignment; typed
  `operator=` completed for int/i64/f64/bool/char/byte —
  `operator=(int)` was declared but undefined). Deleted:
  `set_by_name`, `set_text`, `text`, `get_by_name`.
- Lookup: `command_property_search_id_array` /
  `command_property_search_name_array` 1-line passthroughs over
  `entity_search_*_array` (entity naming convention).
- `command_add` reworked: internal `command_add_internal`
  (`entity_allocate_array` append) shared by all paths; public
  guard downgraded reject -> warn (hand-built property commands
  supported, discouraged). New `entity_allocate_array` in
  `tachyon_entity.h` (name-arg parity with `entity_allocate`).
- Console property branch rewired to the single set path
  (parse via `dynamic_primitive_from_string`, assign via `set`;
  get via `to_string`). Defaults + ENG `debug_test_text`
  migrated to `command_property_register`.
- `dynamic_primitive` traits: `dynamic_traits<T>`
  specializations (tag/field/copy/destroy/parse) in
  `tachyon_internals.h`; `copy_from`/`clean_old`/`from_string`/
  `to_string` rewritten onto them (formatting deleted from
  traits — `to_string` formats fields directly so
  `formatter<T>`/`format_as` apply). New `dynamic_visit` +
  checked `dynamic_get<T>` as the generic consumer core.
  Plain `get_*` kept (debuggability); note their tag checks
  for float/bool/char still test `integer_` (pre-existing bug,
  now bypassable via `dynamic_get<T>`).

Flow coverage vs owner statement:
- write: `command_property_set` ✓
- update: in-set assign ✓ (no dirty/version marking yet)
- serialize: `to_string`/`from_string` ✓ (console only; no
  config-file persistence yet)
- thread synchronization: NONE ✗ (direct calls; console queue
  drained on reader thread). Next work.
- functor report: `on_change` synchronous in `set` ✓ (fires on
  caller's thread; GUI thread-affinity is part of sync work)

## Out of scope

- Bound-pointer mode, pull-on-get semantics.
- Vector/compound values, `tyon_string`, `pointer_` properties.
- Config-file interop (`config_option`, `config_file_load_strings`).
- Persistence to disk, change history/watchers, thread locking
  (console + API assumed same-thread in v1; note as caveat).
  Thread-sync stage of the owner flow remains open work.
- Fixing `dynamic_primitive_from_string` substrate quirks.
- `command_property_user` wrapper (deleted, see above).
- GUI widget binding surface (widget <-> property id, refresh
  on change): motivating consumer, not yet designed.

## Questions (open points)

1. `tachyon.command` registration: RESOLVED externally —
   row exists (`{ "tachyon.library" }`), gate call in
   `command_init`. `tachyon.thread` dep still open.
2. `description`/`aliases` on the register call: still open
   (scaffold kept minimal; auto command gets empty values).
3. `boolean_` text forms (`true`/`false` vs substrate `1`/`0`):
   still open; console parse unchanged.
4. Name casing: exact-match only still assumed.
5. NEW (2026-12-18): thread synchronization design — how do
   cross-thread sets reach the owning thread (posting queue vs
   lock), and does `on_change` fire on the writer thread or
   the owner thread? GUI binding surface design likewise open.
