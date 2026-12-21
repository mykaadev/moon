#pragma once

#include "CoreMinimal.h"
#include "Modules/TKeyedRegistry.h"
#include "Rendering/Data/FPostProcessDesc.h"

// The passes that modules add after the tonemap. Register them in MModule::Register, before the renderer starts
class MPostProcesses final : public TKeyedRegistry<FPostProcessDesc, &FPostProcessDesc::Name>
{
};
