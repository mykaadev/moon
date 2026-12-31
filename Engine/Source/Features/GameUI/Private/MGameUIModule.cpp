#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "GameUI/Types/FGameUIAssetTypes.h"

// The game's own screens and widgets: the module registers the font, widget and style asset types
class MGameUIModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FGameUIAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
    }
};

IMPLEMENT_MODULE(MGameUIModule)
