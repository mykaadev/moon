#pragma once

#include "CoreMinimal.h"
#include "ViewportPanel/Data/FViewBookmarkList.h"

// View bookmarks: a view of a scene kept in one of nine slots, to come back to. Every scene's
// bookmarks live in one list, kept in a file in the user's data folder,
// Engine/Bookmarks/<Project>Editor.toml
//
//     FViewBookmarks::Set(List, "Scenes/Moon", 2, View.GetPose());
//     if (const TOptional<FEditorViewPose> Saved = FViewBookmarks::Find(List, "Scenes/Moon", 2)) { View.MoveTo(*Saved); }
class FViewBookmarks final
{
public: // Functions
    FViewBookmarks() = delete;

    /** Sets the bookmark Slot of Scene in List to Pose, replacing the one there was */
    static void Set(FViewBookmarkList& List, FStringView Scene, int32 Slot, const FEditorViewPose& Pose);

    /** The view kept in the bookmark Slot of Scene, or nothing when the slot is empty */
    [[nodiscard]] static TOptional<FEditorViewPose> Find(const FViewBookmarkList& List, FStringView Scene, int32 Slot);

    /** The slots of Scene that hold a bookmark, in order */
    [[nodiscard]] static TArray<int32> GetSlots(const FViewBookmarkList& List, FStringView Scene);

    /** Writes List as the bookmarks of ProjectName's editor */
    static TResult<void> Save(const FViewBookmarkList& List, FStringView ProjectName);

    /** The bookmarks of ProjectName's editor; none when it has no file yet */
    [[nodiscard]] static TResult<FViewBookmarkList> Load(FStringView ProjectName);

    /** The bookmarks as the file holds them */
    [[nodiscard]] static FString Write(const FViewBookmarkList& List);

    /** Bookmarks from the text of a file, leaving out those with a slot or view out of range */
    [[nodiscard]] static TResult<FViewBookmarkList> Read(FStringView Text);

    /** The number of slots, numbered from 1 */
    static constexpr int32 SlotCount = 9;

private: // Variables
    /** The folder of the user's data that holds the bookmark files */
    static constexpr FStringView Folder = "Bookmarks";
};
