/**
Model ID: meta/muse-ember (per session system context)
Date: [2026-12-15]
Purpose: entity subsystem dependency-ordering test for
entity_validate_subsystems() in tachyon_entity.h. Lives here (not in
unity_catch2_core.cpp) so AI-generated tests stay out of hand-written
test files. Drop in by #include from unity_catch2_core.cpp.
*/

TEST_CASE( "entity subsystem dependency ordering" )
{
    // Spec from tachyon usage memory:
    //   g_thread -> g_library, g_logger -> g_library
    //   linux -> g_logger, g_library; container -> g_logger
    //   g_library -> allocators -> math
    //   entity -> g_library, containers
    //   assets -> linux, windows, g_library
    //   vulkan -> linux, windows, sdl, containers, g_library
    // windows/sdl/containers unlisted: roots with no deps.
    array<fstring> order_spec
    { "math", "allocators", "g_library", "g_thread", "g_logger",
      "entity", "linux", "container", "assets", "vulkan",
      "windows", "sdl", "containers" };
    // per-system deps, parallel to order_spec
    array<array<fstring>> deps_spec = {
        array<fstring>{},
        array<fstring>{ "math" },
        array<fstring>{ "allocators" },
        array<fstring>{ "g_library" },
        array<fstring>{ "g_library" },
        array<fstring>{ "g_library", "containers" },
        array<fstring>{ "g_logger", "g_library" },
        array<fstring>{ "g_logger" },
        array<fstring>{ "linux", "windows", "g_library" },
        array<fstring>{ "linux", "windows", "sdl", "containers", "g_library" },
        array<fstring>{},
        array<fstring>{},
        array<fstring>{},
    };

    // Names must all be registered before any dep lookup. Doing both in
    // one interleaved loop broke deps on later-registered roots
    // (containers/windows/sdl looked up as unknown).
    i64 i_spec = order_spec.size();
    array<uid> system_ids;
    for (i64 i = 0; i < i_spec; ++i)
    {   uid system_id = uuid_generate();
        entity_register_name( system_id, order_spec[i] );
        system_ids.push_tail( system_id );
    }
    for (i64 i = 0; i < i_spec; ++i)
    {
        entity_subsystem subsystem;
        subsystem.id = entity_uid<entity_subsystem>( system_ids[i] );
        subsystem.dependencies.change_allocation( deps_spec[i].size() );
        i64 i_dep_count = deps_spec[i].size();
        for (i64 i_dep = 0; i_dep < i_dep_count; ++i_dep)
        {
            uid dependency_id =
                entity_lookup_id_by_name( deps_spec[i][i_dep] );
            subsystem.dependencies.push_tail( dependency_id );
        }
        g_entity->subsystems.push_tail( subsystem );
    }

    entity_subsystem_validation validation = entity_validate_subsystems();
    CHECK( validation.is_valid );
    CHECK( validation.initialization_order.size() == i_spec );
    CHECK( validation.initialization_layers.size() == 6 );

    // Order property: every dependency appears strictly before its dependent.
    auto index_of = [&validation]( fstring name ) -> i64
    {
        i64 i_limit = validation.initialization_order.size();
        for (i64 i = 0; i < i_limit; ++i)
        {
            bool name_match = (validation.initialization_order[i] == name);
            if (name_match) { return i; }
        }
        return -1;
    };
    for (i64 i = 0; i < i_spec; ++i)
    {
        i64 i_dep_count = deps_spec[i].size();
        for (i64 i_dep = 0; i_dep < i_dep_count; ++i_dep)
        {
            i64 i_dep_pos = index_of( deps_spec[i][i_dep] );
            i64 i_system_pos = index_of( order_spec[i] );
            bool ordered = (i_dep_pos < i_system_pos);
            CHECK( ordered );
        }
    }
    // Layer g_thread/g_logger/entity after g_library; assets/vulkan last.
    CHECK( index_of( "math" ) < index_of( "allocators" ) );
    CHECK( index_of( "allocators" ) < index_of( "g_library" ) );
    CHECK( index_of( "g_library" ) < index_of( "vulkan" ) );
    CHECK( index_of( "assets" ) < index_of( "vulkan" ) );

    // Print the dependency order for manual inspection.
    i64 i_layer_count = validation.initialization_layers.size();
    for (i64 i_layer = 0; i_layer < i_layer_count; ++i_layer)
    {
        auto& layer = validation.initialization_layers[i_layer];
        i64 i_name_count = layer.subsystem_names.size();
        fstring layer_line;
        for (i64 i_name = 0; i_name < i_name_count; ++i_name)
        {
            layer_line += layer.subsystem_names[i_name];
            bool more_names = (i_name + 1 < i_name_count);
            if (more_names) { layer_line += ", "; }
        }
        TYON_LOGF( "layer {}: {}", i_layer, layer_line );
    }
    i64 i_order_count = validation.initialization_order.size();
    for (i64 i = 0; i < i_order_count; ++i)
    {
        TYON_LOGF( "init order {}: {}", i, validation.initialization_order[i] );
    }
}
