#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of the editor's tools, made in order when the editor starts
class MEditorTools final : public TKeyedRegistry<FEditorToolDesc, &FEditorToolDesc::Id>
{
};
