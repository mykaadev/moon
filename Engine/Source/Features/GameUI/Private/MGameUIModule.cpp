#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "GameUI/Types/FGameUIAssetTypes.h"

// The game's own screens and widgets: the module registers the font, widget and style asset types
class MGameUIModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.AddRegistry<MWidgetTypeRegistry>();
        FGameUIAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>(), Registries.GetRegistry<MWidgetTypeRegistry>());
    }
};

IMPLEMENT_MODULE(MGameUIModule)
