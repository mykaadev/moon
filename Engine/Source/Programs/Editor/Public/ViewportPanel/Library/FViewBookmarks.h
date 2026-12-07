#pragma once

#include "CoreMinimal.h"
#include "ViewportPanel/ViewportPanelTypes.h"

// View bookmarks: a view of a scene kept in one of nine slots, to come back to. Every scene's
// bookmarks live in one text, one entry per bookmark separated by ";", each entry
// "Scene|Slot|View|X|Y|Z|PixelsPerCentimeter|Yaw|Pitch|Distance"
//
//     Text = FViewBookmarks::Set(Text, "Scenes/Moon", 2, View.GetPose());
//     if (const TOptional<FEditorViewPose> Saved = FViewBookmarks::Find(Text, "Scenes/Moon", 2)) { View.MoveTo(*Saved); }
class FViewBookmarks final
{
public: // Functions
    FViewBookmarks() = delete;

    /** Text with the bookmark Slot of Scene set to Pose, replacing the one there was */
    [[nodiscard]] static FString Set(FStringView Text, FStringView Scene, int32 Slot, const FEditorViewPose& Pose);

    /** The view kept in the bookmark Slot of Scene, or nothing when the slot is empty */
    [[nodiscard]] static TOptional<FEditorViewPose> Find(FStringView Text, FStringView Scene, int32 Slot);

    /** The slots of Scene that hold a bookmark, in order */
    [[nodiscard]] static TArray<int32> GetSlots(FStringView Text, FStringView Scene);

    /** One pose as text: "View|X|Y|Z|PixelsPerCentimeter|Yaw|Pitch|Distance" */
    [[nodiscard]] static FString WriteView(const FEditorViewPose& Pose);

    /** The view that WriteView wrote, or nothing when the text is not one */
    [[nodiscard]] static TOptional<FEditorViewPose> ReadView(FStringView Text);

    /** The number of slots, numbered from 1 */
    static constexpr int32 SlotCount = 9;

private: // Functions
    /** True when Entry is the bookmark Slot of Scene */
    [[nodiscard]] static bool IsEntryOf(const FString& Entry, FStringView Scene, int32 Slot);
};
