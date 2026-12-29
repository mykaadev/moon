#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Tiles/Types/FTileSet.h"
#include "World/DataFiles/Libraries/LDataAssetTypesLibrary.h"

// Tile layers, which levels of 2D scenes are painted with, and the sets of tiles that they show
class MTilesModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAssetTypeDesc Set;
        Set.Icon = EUIIcon::Grid;
        Set.Hue = EUIHue::Green;
        Set.Tone = EUITone::Accent;
        Set.Order = 5;
        LDataAssetTypesLibrary::Register<FTileSet>(Registries.GetRegistry<MAssetTypeRegistry>(), MoveTemp(Set));
    }
};

IMPLEMENT_MODULE(MTilesModule)
