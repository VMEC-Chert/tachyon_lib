
namespace tyon
{
static bool _register_subsystem_1 = subsystem_register(
    "tachyon.subsystem"_pstr, {} );
static bool _register_subsystem_2 = subsystem_register(
    "tachyon.entity"_pstr, { "tachyon.library"_pstr} );

    entity_context* g_entity = new entity_context{};
}
