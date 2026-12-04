#include "FMoonMinerTypes.h"

#include "Base/MBase.h"
#include "Components/MComponentRegistry.h"
#include "Debris/MDebris.h"
#include "Rocks/MRock.h"
#include "Run/Components/MiningComponents.h"
#include "Ship/MMiningLaser.h"
#include "Ship/MShipController.h"
#include "Ship/MThrusterFlame.h"

void FMoonMinerTypes::Register(MComponentRegistry& Types)
{
    Types.Register<MShipController>();
    Types.Register<MMiningLaser>();
    Types.Register<MThrusterFlame>();
    Types.Register<MRock>();
    Types.Register<MDebris>();
    Types.Register<MBase>();
    Types.Register<FMoonMinerViewComponent>();
    Types.RegisterSceneSettings<FMiningRunSettings>();
}
