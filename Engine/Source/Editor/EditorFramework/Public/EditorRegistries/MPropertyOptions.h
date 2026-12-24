#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of the lists that Options(...) markers name
class MPropertyOptions final : public TKeyedRegistry<FPropertyOptionsDesc, &FPropertyOptionsDesc::Name>
{
};
