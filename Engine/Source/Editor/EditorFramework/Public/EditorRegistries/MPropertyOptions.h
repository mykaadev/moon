#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of the named choice providers that Options(...) markers ask for, such as a mesh's parts. EditorFramework makes it; editor modules fill it in their Register
class MPropertyOptions final : public TKeyedRegistry<FPropertyOptionsDesc, &FPropertyOptionsDesc::Name>
{
};
