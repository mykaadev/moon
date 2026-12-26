#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "UI/Libraries/LUIDeveloperLibrary.h"
#include "UI/Registries/MUIPanelRegistry.h"

// The UI: it makes the registry of the panels that the UI draws, and adds its developer tools
class MUIModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.AddRegistry<MUIPanelRegistry>();
        LUIDeveloperLibrary::Register(Registries);
    }
};

IMPLEMENT_MODULE(MUIModule)
