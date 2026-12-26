#pragma once

#include "Core/Modules/Types/TKeyedRegistry.h"
#include "World/Graphs/Types/FGraphKindDesc.h"

// The kinds of graphs that modules own, by the name of their asset type
class MGraphKindRegistry final : public TKeyedRegistry<FGraphKindDesc, &FGraphKindDesc::Name>
{
};
