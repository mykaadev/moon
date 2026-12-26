#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "EditorFramework/EditorRegistries/Types/EditorRegistriesTypes.h"

// The registry of what modules add to the windows of graphs; editor modules fill it in Register
class MGraphPaneRegistry final : public TKeyedRegistry<FGraphPaneDesc, &FGraphPaneDesc::Id>
{
};
