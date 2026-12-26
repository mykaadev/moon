#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "EditorFramework/EditorRegistries/Types/EditorRegistriesTypes.h"

// The registry of the editor's tools, made in order when the editor starts
class MEditorToolRegistry final : public TKeyedRegistry<FEditorToolDesc, &FEditorToolDesc::Id>
{
};
