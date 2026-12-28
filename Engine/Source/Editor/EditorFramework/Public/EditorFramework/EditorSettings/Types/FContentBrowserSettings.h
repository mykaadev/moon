#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/EditorSettings/Types/EditorSettingsTypes.h"

// What a person chose in the Content Browser, kept between runs
struct FContentBrowserSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "editor.ContentBrowser";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Editor";

    /** The width of the folders, in pixels before scaling */
    MPROPERTY(Setting, Preference, Advanced, ClampMin(0.0f), Units("px"), Tooltip("The width of the Content Browser's folders, in pixels before scaling"))
    float FoldersWidth = 170.0f;

    /** The width of the details, in pixels before scaling */
    MPROPERTY(Setting, Preference, Advanced, ClampMin(0.0f), Units("px"), Tooltip("The width of the Content Browser's details, in pixels before scaling"))
    float DetailsWidth = 270.0f;

    /** How big the tiles are */
    MPROPERTY(Setting, Preference, Tooltip("How big the Content Browser's tiles are"))
    EContentTileSize Tiles = EContentTileSize::Medium;
};
