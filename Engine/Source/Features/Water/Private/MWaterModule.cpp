#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Water/Subsystems/SWaterSubsystem.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"

// Lakes, rivers, oceans and waterfalls; their component and their kinds register themselves
class MWaterModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        SWaterSubsystem::RegisterCategories(Registries.GetRegistry<MDebugCategoryRegistry>());
    }
};

IMPLEMENT_MODULE(MWaterModule)
