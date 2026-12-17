# Style preferences

From mallchad's guidance (this session).

- Indices: `i_name` (`i_` prefix means index). `i_system_limit`,
  `i_dependency_count`, `i_layer_limit`, `i_dependent_limit`.
- Conditions: named `bool`s, descriptive names (`index_in_range`,
  `id_invalid`). No suffix schemes (no `_presumption`).
- Enums: `e_type::name` — prefix on the type only, not the enumerators
  (`e_vulkan_object::image`, not `e_vulkan_object::e_image`). Every `e_`
  enum has `none = 0`, `any = 1`.
- Full names over abbreviations. `array<fstring>` nesting is suspect;
  bundle into a struct (`entity_subsystem_layer`).
- Line length: 80 soft cap, 100 hard cap. Roll short splits into one
  line when it fits.
- Incremental diffs: surgical edits, not full-file rewrites. AI code in
  `tests/ai_generated/`, not handwritten test files.
- Document enum semantics above each entry.
- Non-constructor initialization functions: `object_name_init( type*
  object )` — free function, object pointer first (e.g.
  `vulkan_mesh_init( mesh* arg )`, `library_context_init(
  library_context* arg )`; cf. `tachyon_library.h:185` decl in
  `tachyon_internals.h`). Exceptions noted 2026-12-17: subsystem
  globals take no object (`platform_init()`, `command_init()`,
  `sdl_init()`, `ui_init()`, `vulkan_init()`, `asset_machinery_init()`);
  `thread_self_init( thread_options options )` takes options by value;
  `render_init( render_args* args )` conforms.
