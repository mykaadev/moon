#pragma once

#include "Graphs/Data/FGraphKindDesc.h"
#include "Modules/TKeyedRegistry.h"

// The kinds of graphs that modules own, by the name of their asset type
class MGraphKinds final : public TKeyedRegistry<FGraphKindDesc, &FGraphKindDesc::Name>
{
};
