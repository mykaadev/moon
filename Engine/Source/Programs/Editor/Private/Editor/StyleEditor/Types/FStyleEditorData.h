#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/AssetEditors/Types/FOpenAssetFile.h"
#include "GameUI/Types/FWidgetStyleSet.h"

// The style editor's state. Its library writes it; its view reads it to draw
struct FStyleEditorData final : FOpenAssetFile
{
    /** The styles, with a change that is being made */
    FWidgetStyleSet Set;

    /** The chosen style, by its place, or IndexNone */
    int32 Selected = IndexNone;
};
