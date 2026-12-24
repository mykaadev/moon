#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of the kinds of graphs that the editor makes, which graph.show reads; editor modules fill it in Register
class MGraphViews final : public TKeyedRegistry<FGraphViewDesc, &FGraphViewDesc::Kind>
{
};
