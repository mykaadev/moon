#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "UI/MUIPanelRegistry.h"

// The UI: it makes the registry of the panels that the UI draws
class MUIModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override { Registries.Add<MUIPanelRegistry>(); }
};

IMPLEMENT_MODULE(MUIModule)
