#include "Developer/FUIDeveloper.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "UI/MUIPanelRegistry.h"

// The UI: it makes the registry of the panels that the UI draws, and adds its developer tools
class MUIModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.AddRegistry<MUIPanelRegistry>();
        FUIDeveloper::Register(Registries);
    }
};

IMPLEMENT_MODULE(MUIModule)
