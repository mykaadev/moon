#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "EditorFramework/EditorRegistries/Types/EditorRegistriesTypes.h"

// The registry of the kinds of graphs that the editor makes, which graph.show reads; editor modules fill it in Register
class MGraphViewRegistry final : public TKeyedRegistry<FGraphViewDesc, &FGraphViewDesc::Kind>
{
};
