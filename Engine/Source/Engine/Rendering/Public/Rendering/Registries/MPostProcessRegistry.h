#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "Rendering/Types/FPostProcessDesc.h"

// The passes that modules add after the tonemap. Register them in MModule::Register, before the renderer starts
class MPostProcessRegistry final : public TKeyedRegistry<FPostProcessDesc, &FPostProcessDesc::Name>
{
};
