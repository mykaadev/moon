#include "ViewportPanel/Library/FViewBookmarks.h"

#include "Common/Library/FEditorUserFiles.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"

void FViewBookmarks::Set(FViewBookmarkList& List, FStringView Scene, int32 Slot, const FEditorViewPose& Pose)
{
    List.Bookmarks.RemoveAll([Scene, Slot](const FViewBookmark& Bookmark) { return Bookmark.Scene == Scene && Bookmark.Slot == Slot; });
    FViewBookmark Added;
    Added.Scene = FString(Scene);
    Added.Slot = Slot;
    Added.Pose = Pose;
    List.Bookmarks.Add(MoveTemp(Added));
}

TOptional<FEditorViewPose> FViewBookmarks::Find(const FViewBookmarkList& List, FStringView Scene, int32 Slot)
{
    for (const FViewBookmark& Bookmark : List.Bookmarks)
    {
        if (Bookmark.Scene == Scene && Bookmark.Slot == Slot)
        {
            return Bookmark.Pose;
        }
    }
    return {};
}

TArray<int32> FViewBookmarks::GetSlots(const FViewBookmarkList& List, FStringView Scene)
{
    TArray<int32> Slots;
    for (int32 Slot = 1; Slot <= SlotCount; ++Slot)
    {
        if (Find(List, Scene, Slot).IsSet())
        {
            Slots.Add(Slot);
        }
    }
    return Slots;
}

TResult<void> FViewBookmarks::Save(const FViewBookmarkList& List, FStringView ProjectName)
{
    return FEditorUserFiles::Save(Folder, ProjectName, Write(List));
}

TResult<FViewBookmarkList> FViewBookmarks::Load(FStringView ProjectName)
{
    const TResult<TOptional<FString>> Text = FEditorUserFiles::Load(Folder, ProjectName);
    ENGINE_RETURN_IF_ERROR(Text);
    if (!Text.GetValue().IsSet())
    {
        return FViewBookmarkList();
    }
    return Read(Text.GetValue().GetValue());
}

FString FViewBookmarks::Write(const FViewBookmarkList& List)
{
    return FPropertyText::WriteDocument(FReflection::GetStruct<FViewBookmarkList>(), &List, "ViewBookmarks");
}

TResult<FViewBookmarkList> FViewBookmarks::Read(FStringView Text)
{
    FViewBookmarkList List;
    ENGINE_RETURN_IF_ERROR(FPropertyText::ReadDocument(FReflection::GetStruct<FViewBookmarkList>(), &List, Text, "ViewBookmarks"));
    List.Bookmarks.RemoveAll([](const FViewBookmark& Bookmark)
        { return Bookmark.Slot < 1 || Bookmark.Slot > SlotCount || Bookmark.Pose.PixelsPerCentimeter <= 0.0f; });
    return List;
}
