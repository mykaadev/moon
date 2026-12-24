#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of what modules add to the windows of graphs; editor modules fill it in Register
class MGraphPanes final : public TKeyedRegistry<FGraphPaneDesc, &FGraphPaneDesc::Id>
{
};
