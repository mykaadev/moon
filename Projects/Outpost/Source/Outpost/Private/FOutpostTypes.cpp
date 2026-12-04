#include "FOutpostTypes.h"

#include "Camera/MChaseCamera.h"
#include "Camera/MPhotoMode.h"
#include "Components/MComponentRegistry.h"
#include "Delivery/Components/FCargoComponent.h"
#include "Delivery/MDeliveryBay.h"
#include "Rover/MRoverAutopilot.h"
#include "Rover/MRoverController.h"
#include "Scatter/MRockScatter.h"
#include "Setup/Components/FOutpostGameComponent.h"

void FOutpostTypes::Register(MComponentRegistry& Types)
{
    Types.Register<FOutpostGameComponent>();
    Types.Register<FCargoComponent>();
    Types.Register<MRoverController>();
    Types.Register<MRoverAutopilot>();
    Types.Register<MChaseCamera>();
    Types.Register<MPhotoMode>();
    Types.Register<MDeliveryBay>();
    MRockScatter::RegisterComponents(Types);
}
