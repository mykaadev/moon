#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "UI/MUIPanelRegistry.h"

#if !ENGINE_BUILD_SHIPPING
    #include "Developer/FUIDeveloper.h"
#endif

// The UI: it makes the registry of the panels that the UI draws, and adds its developer tools
class MUIModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.Add<MUIPanelRegistry>();
#if !ENGINE_BUILD_SHIPPING
        FUIDeveloper::Register(Registries);
#endif
    }
};

IMPLEMENT_MODULE(MUIModule)
