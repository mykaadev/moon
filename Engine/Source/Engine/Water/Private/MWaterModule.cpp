#include "Components/MComponentRegistry.h"
#include "Modules/MKindRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Water/MWater.h"
#include "Water/WaterBodies.h"

// Lakes, rivers, oceans and waterfalls; their component registers itself
class MWaterModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MWater::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        MKindRegistry& Kinds = Registries.GetRegistry<MKindRegistry>();
        Kinds.Register<FWaterBody, FWaterLake>("Lake");
        Kinds.Register<FWaterBody, FWaterRectangle>("Rectangle");
        Kinds.Register<FWaterBody, FWaterRiver>("River");
        Kinds.Register<FWaterBody, FWaterFall>("Waterfall");
    }
};

IMPLEMENT_MODULE(MWaterModule)
