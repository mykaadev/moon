#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/MTerrain.h"

// The height-map terrain and the areas that cut holes in it: their components, subsystem and
// debug category
class MTerrainModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        MTerrain::RegisterComponents(Types);
        MTerrain::RegisterSubsystem(Types);
        FAreas::RegisterCategory(Registries.GetRegistry<MDebugCategories>());
    }
};

IMPLEMENT_MODULE(MTerrainModule)
