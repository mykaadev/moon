#include "Assets/MAssetKinds.h"
#include "GameUI/FGameUIAssetKinds.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The game's own screens and widgets: the module registers the font, widget and style asset kinds
class MGameUIModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override { FGameUIAssetKinds::Register(Registries.Get<MAssetKinds>()); }
};

IMPLEMENT_MODULE(MGameUIModule)
