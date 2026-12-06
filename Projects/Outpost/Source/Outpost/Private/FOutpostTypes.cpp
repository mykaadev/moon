#include "FOutpostTypes.h"

#include "Camera/MChaseCamera.h"
#include "Comms/MDishSweep.h"
#include "Components/MComponentRegistry.h"
#include "Delivery/Components/FCargoComponent.h"
#include "Delivery/MDeliveryBay.h"
#include "Rover/Components/FAutopilotRouteComponent.h"
#include "Rover/MRoverAutopilot.h"
#include "Rover/MRoverController.h"
#include "Scatter/MRockScatter.h"
#include "Setup/Data/FOutpostGameSettings.h"

void FOutpostTypes::Register(MComponentRegistry& Types)
{
    Types.RegisterStruct<FOutpostGameSettings>();
    Types.Register<FAutopilotRouteComponent>();
    Types.Register<FCargoComponent>();
    Types.Register<MRoverController>();
    Types.Register<MRoverAutopilot>();
    Types.Register<MChaseCamera>();
    Types.Register<MDeliveryBay>();
    Types.Register<MDishSweep>();
    MRockScatter::RegisterModule(Types);
}
