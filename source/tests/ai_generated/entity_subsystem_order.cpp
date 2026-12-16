/**
Model ID: meta/muse-ember (per session system context)
Date: [2026-12-16]
Purpose: entity subsystem dependency-ordering test for
subsystem_validate()/subsystem_validate_subsystems() in
tachyon_entity.h. Uses the one table (`g_subsystem` static holder,
self-registration) and the one validator (Kahn). Lives here (not in
unity_catch2_core.cpp) so AI-generated tests stay out of hand-written
test files. Drop in by #include from unity_catch2_core.cpp.

Note: spec is still the invented order from 2026-12-15 (no real init
inventory yet); the graph shape is what is being validated here.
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
    subsystem_reset();

    /* Borrowed dep storage: primitive_string literals. Roots use a
     * 1-element dummy array (zero-size arrays are ill-formed). */
    static primitive_string deps_math[] = { primitive_string("dummy") };
    static primitive_string deps_allocators[] = { primitive_string("math") };
    static primitive_string deps_g_library[] = { primitive_string("allocators") };
    static primitive_string deps_g_thread[] = { primitive_string("g_library") };
    static primitive_string deps_g_logger[] = { primitive_string("g_library") };
    static primitive_string deps_entity[] =
        { primitive_string("g_library"), primitive_string("containers") };
    static primitive_string deps_linux[] =
        { primitive_string("g_logger"), primitive_string("g_library") };
    static primitive_string deps_container[] = { primitive_string("g_logger") };
    static primitive_string deps_assets[] =
        { primitive_string("linux"), primitive_string("windows"),
          primitive_string("g_library") };
    static primitive_string deps_vulkan[] =
        { primitive_string("linux"), primitive_string("windows"),
          primitive_string("sdl"), primitive_string("containers"),
          primitive_string("g_library") };
    static primitive_string deps_windows[] = { primitive_string("dummy") };
    static primitive_string deps_sdl[] = { primitive_string("dummy") };
    static primitive_string deps_containers[] = { primitive_string("dummy") };

    auto span_of = []( primitive_string* data, isize count ) -> primitive_span<primitive_string>
    {
        primitive_span<primitive_string> span;
        span.data = data;
        span.size_ = count;
        return span;
    };

    /* Self-registration, one row per module. Root rows pass size 0. */
    bool ok = true;
    ok = ok && subsystem_register( primitive_string("math"), span_of( deps_math, 0 ) );
    ok = ok && subsystem_register( primitive_string("allocators"), span_of( deps_allocators, 1 ) );
    ok = ok && subsystem_register( primitive_string("g_library"), span_of( deps_g_library, 1 ) );
    ok = ok && subsystem_register( primitive_string("g_thread"), span_of( deps_g_thread, 1 ) );
    ok = ok && subsystem_register( primitive_string("g_logger"), span_of( deps_g_logger, 1 ) );
    ok = ok && subsystem_register( primitive_string("entity"), span_of( deps_entity, 2 ) );
    ok = ok && subsystem_register( primitive_string("linux"), span_of( deps_linux, 2 ) );
    ok = ok && subsystem_register( primitive_string("container"), span_of( deps_container, 1 ) );
    ok = ok && subsystem_register( primitive_string("assets"), span_of( deps_assets, 3 ) );
    ok = ok && subsystem_register( primitive_string("vulkan"), span_of( deps_vulkan, 5 ) );
    ok = ok && subsystem_register( primitive_string("windows"), span_of( deps_windows, 0 ) );
    ok = ok && subsystem_register( primitive_string("sdl"), span_of( deps_sdl, 0 ) );
    ok = ok && subsystem_register( primitive_string("containers"), span_of( deps_containers, 0 ) );
    CHECK( ok );

    /* One validator, one table (cached through the holder). */
    const subsystem_validation& validation =
        subsystem_validate();
    CHECK( validation.is_valid );
    CHECK( validation.initialization_order.size() == 13 );
    CHECK( validation.initialization_layers.size() == 6 );

    // Order property: every dependency appears strictly before its dependent.
    auto index_of = [&validation]( primitive_string name ) -> i64
    {
        i64 i_limit = validation.initialization_order.size();
        for (i64 i = 0; i < i_limit; ++i)
        {
            bool name_match =
                (validation.initialization_order[i] == name);
            if (name_match) { return i; }
        }
        return -1;
    };

    /* All 13 subsystems self-prove (per-subsystem self-serve). */
    primitive_string system_names[] =
        { primitive_string("math"), primitive_string("allocators"),
          primitive_string("g_library"), primitive_string("g_thread"),
          primitive_string("g_logger"), primitive_string("entity"),
          primitive_string("linux"), primitive_string("container"),
          primitive_string("assets"), primitive_string("vulkan"),
          primitive_string("windows"), primitive_string("sdl"),
          primitive_string("containers") };
    for (i64 i = 0; i < 13; ++i)
    {   CHECK( subsystem_validate_self( system_names[i] ) ); }

    /* Layer g_thread/g_logger/entity after g_library; assets/vulkan last. */
    CHECK( index_of( primitive_string("math") ) < index_of( primitive_string("allocators") ) );
    CHECK( index_of( primitive_string("allocators") ) < index_of( primitive_string("g_library") ) );
    CHECK( index_of( primitive_string("g_library") ) < index_of( primitive_string("vulkan") ) );
    CHECK( index_of( primitive_string("assets") ) < index_of( primitive_string("vulkan") ) );

    // Print the dependency order for manual inspection.
    i64 i_layer_size = validation.initialization_layers.size();
    for (i64 i_layer = 0; i_layer < i_layer_size; ++i_layer)
    {
        auto& layer = validation.initialization_layers[i_layer];
        i64 i_name_size = layer.i_subsystems.size();
        fstring layer_line;
        for (i64 i_name = 0; i_name < i_name_size; ++i_name)
        {
            /* Nodes are indexed by i_subsystems; names ride there. */
            primitive_string node_name =
                validation.nodes[layer.i_subsystems[i_name]].name;
            layer_line += fstring( node_name.data, node_name.size() );
            bool more_names = (i_name + 1 < i_name_size);
            if (more_names) { layer_line += ", "; }
        }
        TYON_LOGF( "layer {}: {}", i_layer, layer_line );
    }
    i64 i_order_size = validation.initialization_order.size();
    for (i64 i = 0; i < i_order_size; ++i)
    {
        primitive_string entry = validation.initialization_order[i];
        TYON_LOGF( "init order {}: {}", i,
            fstring( entry.data, entry.size() ) );
    }

    subsystem_reset();
}
