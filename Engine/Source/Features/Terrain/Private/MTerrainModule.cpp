#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Terrain/Libraries/LAreasLibrary.h"
#include "Terrain/Types/FTerrainAssetTypes.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"

// The terrain with its sculpts, modifiers and hole areas; its components and kinds register themselves
class MTerrainModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FTerrainAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
        LAreasLibrary::RegisterCategory(Registries.GetRegistry<MDebugCategoryRegistry>());
    }
};

IMPLEMENT_MODULE(MTerrainModule)
