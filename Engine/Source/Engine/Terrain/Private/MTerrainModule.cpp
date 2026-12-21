#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Terrain/FTerrainAssetTypes.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/MTerrain.h"
#include "Terrain/MTerrainSculpts.h"

// The terrain with its sculpts and hole areas; its components register themselves
class MTerrainModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        MTerrainSculpts::RegisterSubsystem(Types);
        MTerrain::RegisterSubsystem(Types);
        FTerrainAssetTypes::Register(Registries.GetRegistry<MAssetTypes>());
        FAreas::RegisterCategory(Registries.GetRegistry<MDebugCategories>());
    }
};

IMPLEMENT_MODULE(MTerrainModule)
