#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "UI/MUIPanelRegistry.h"

#if !ENGINE_BUILD_SHIPPING
    #include "Developer/FUIDeveloper.h"
    #include "Developer/UIInspector/UI/SUIInspectorPanel.h"
#endif

// The UI: it makes the registry of the panels that the UI draws, and adds its developer tools,
// whose panels it keeps
class MUIModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.Add<MUIPanelRegistry>();
#if !ENGINE_BUILD_SHIPPING
        FUIDeveloper::Register(Registries, Inspector);
#endif
    }

#if !ENGINE_BUILD_SHIPPING
private: // Variables
    /** The UI Inspector panel */
    SUIInspectorPanel Inspector;
#endif
};

IMPLEMENT_MODULE(MUIModule)
