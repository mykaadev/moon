#include "ViewportPanel/Library/FViewBookmarks.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"

void FViewBookmarks::Set(FViewBookmarkList& List, FStringView Scene, int32 Slot, const FEditorViewPose& Pose)
{
    List.Bookmarks.RemoveAll([Scene, Slot](const FViewBookmark& Bookmark) { return Bookmark.Scene == Scene && Bookmark.Slot == Slot; });
    List.Bookmarks.Add({.Scene = FString(Scene), .Slot = Slot, .Pose = Pose});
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

TResult<FString> FViewBookmarks::GetFile(FStringView ProjectName)
{
    const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
    ENGINE_RETURN_IF_ERROR(UserData);
    return FPath::Combine(UserData.GetValue(), FString::Format("Bookmarks/{}Editor.toml", ProjectName));
}

TResult<void> FViewBookmarks::Save(const FViewBookmarkList& List, FStringView ProjectName)
{
    const TResult<FString> File = GetFile(ProjectName);
    ENGINE_RETURN_IF_ERROR(File);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(File.GetValue())));
    return FFileSystem::WriteTextFile(File.GetValue(), Write(List));
}

TResult<FViewBookmarkList> FViewBookmarks::Load(FStringView ProjectName)
{
    const TResult<FString> File = GetFile(ProjectName);
    ENGINE_RETURN_IF_ERROR(File);
    if (!FFileSystem::Exists(File.GetValue()))
    {
        return FViewBookmarkList{};
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    return Read(Text.GetValue());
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
