#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of the editor's tools, which the editor makes in order when it starts.
// EditorFramework makes it; editor modules fill it in their Register
class MEditorTools final : public TKeyedRegistry<FEditorToolDesc, &FEditorToolDesc::Id>
{
};
