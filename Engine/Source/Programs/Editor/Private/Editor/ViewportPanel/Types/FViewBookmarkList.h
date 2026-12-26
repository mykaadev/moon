#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/FViewportViews.h"

// A view of a scene kept in one of the nine bookmark slots, to come back to
struct FViewBookmark final
{
    /** The scene, such as "Scenes/Moon" */
    MPROPERTY()
    FString Scene;

    /** The slot, from 1 to 9 */
    MPROPERTY()
    int32 Slot = 1;

    /** The view */
    MPROPERTY()
    FEditorViewPose Pose;
};

// The view bookmarks of every scene, as their file holds them
struct FViewBookmarkList final
{
    /** The bookmarks, one per scene and slot */
    MPROPERTY()
    TArray<FViewBookmark> Bookmarks;
};
