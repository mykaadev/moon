#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Settings/MSettings.h"
#include "Terrain/Data/FScatterSettings.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/MScatter.h"
#include "Terrain/MTerrain.h"

// The height-map terrain and the scatter that places meshes on it: their components,
// subsystems, debug category and setting
class MTerrainModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        MTerrain::RegisterComponents(Types);
        MScatter::RegisterComponents(Types);
        MTerrain::RegisterSubsystem(Types);
        MScatter::RegisterSubsystem(Types);
        FAreas::RegisterCategory(Registries.GetRegistry<MDebugCategories>());
        static_cast<void>(Registries.GetRegistry<MSettings>().Register<FScatterSettings>({.Prefix = FString(FScatterSettings::Prefix), .Section = "Scatter"}));
    }
};

IMPLEMENT_MODULE(MTerrainModule)
