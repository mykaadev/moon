#include "Editor/ViewportPanel/Libraries/LViewBookmarksLibrary.h"

#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/Common/Libraries/LEditorUserFilesLibrary.h"

void LViewBookmarksLibrary::Set(FViewBookmarkList& List, FStringView Scene, int32 Slot, const FEditorViewPose& Pose)
{
    List.Bookmarks.RemoveAll([Scene, Slot](const FViewBookmark& Bookmark) { return Bookmark.Scene == Scene && Bookmark.Slot == Slot; });
    FViewBookmark Added;
    Added.Scene = FString(Scene);
    Added.Slot = Slot;
    Added.Pose = Pose;
    List.Bookmarks.Add(MoveTemp(Added));
}

TOptional<FEditorViewPose> LViewBookmarksLibrary::Find(const FViewBookmarkList& List, FStringView Scene, int32 Slot)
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

TArray<int32> LViewBookmarksLibrary::GetSlots(const FViewBookmarkList& List, FStringView Scene)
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

TResult<void> LViewBookmarksLibrary::Save(const FViewBookmarkList& List, FStringView ProjectName)
{
    return LEditorUserFilesLibrary::Save(Folder, ProjectName, Write(List));
}

TResult<FViewBookmarkList> LViewBookmarksLibrary::Load(FStringView ProjectName)
{
    const TResult<TOptional<FString>> Text = LEditorUserFilesLibrary::Load(Folder, ProjectName);
    ENGINE_RETURN_IF_ERROR(Text);
    if (!Text.GetValue().IsSet())
    {
        return FViewBookmarkList();
    }
    return Read(Text.GetValue().GetValue());
}

FString LViewBookmarksLibrary::Write(const FViewBookmarkList& List)
{
    return LPropertyTextLibrary::WriteDocument(LReflectionLibrary::GetStruct<FViewBookmarkList>(), &List, "ViewBookmarks");
}

TResult<FViewBookmarkList> LViewBookmarksLibrary::Read(FStringView Text)
{
    FViewBookmarkList List;
    ENGINE_RETURN_IF_ERROR(LPropertyTextLibrary::ReadDocument(LReflectionLibrary::GetStruct<FViewBookmarkList>(), &List, Text, "ViewBookmarks"));
    List.Bookmarks.RemoveAll([](const FViewBookmark& Bookmark)
        { return Bookmark.Slot < 1 || Bookmark.Slot > SlotCount || Bookmark.Pose.PixelsPerCentimeter <= 0.0f; });
    return List;
}
