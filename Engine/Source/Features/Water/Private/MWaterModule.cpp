#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "Water/Subsystems/SWaterSubsystem.h"
#include "Water/Types/WaterBodies.h"
#include "World/Registries/MComponentRegistry.h"

// Lakes, rivers, oceans and waterfalls; their component registers itself
class MWaterModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        SWaterSubsystem::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        MKindRegistry& Kinds = Registries.GetRegistry<MKindRegistry>();
        Kinds.Register<FWaterBody, FWaterLake>("Lake");
        Kinds.Register<FWaterBody, FWaterRectangle>("Rectangle");
        Kinds.Register<FWaterBody, FWaterRiver>("River");
        Kinds.Register<FWaterBody, FWaterFall>("Waterfall");
    }
};

IMPLEMENT_MODULE(MWaterModule)
