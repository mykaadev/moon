#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of named choice providers that Options(...) markers ask for
class MPropertyOptions final : public TKeyedRegistry<FPropertyOptionsDesc, &FPropertyOptionsDesc::Name>
{
};
