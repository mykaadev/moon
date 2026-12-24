#include "Assets/MAssetTypes.h"
#include "GameUI/FGameUIAssetTypes.h"
#include "GameUI/MWidgetTypes.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The game's own screens and widgets: the module registers the font, widget and style asset types
class MGameUIModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.AddRegistry<MWidgetTypes>();
        FGameUIAssetTypes::Register(Registries.GetRegistry<MAssetTypes>(), Registries.GetRegistry<MWidgetTypes>());
    }
};

IMPLEMENT_MODULE(MGameUIModule)
