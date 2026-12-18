#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/MTerrain.h"

// The height-map terrain and hole areas: subsystem and debug category; its components register themselves
class MTerrainModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        MTerrain::RegisterSubsystem(Types);
        FAreas::RegisterCategory(Registries.GetRegistry<MDebugCategories>());
    }
};

IMPLEMENT_MODULE(MTerrainModule)
