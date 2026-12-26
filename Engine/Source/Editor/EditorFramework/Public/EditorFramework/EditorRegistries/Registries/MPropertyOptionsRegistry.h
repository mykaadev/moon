#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "EditorFramework/EditorRegistries/Types/EditorRegistriesTypes.h"

// The registry of the lists that Options(...) markers name
class MPropertyOptionsRegistry final : public TKeyedRegistry<FPropertyOptionsDesc, &FPropertyOptionsDesc::Name>
{
};
