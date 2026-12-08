#include "SceneMenu/Library/FSandboxSceneList.h"

#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FPath.h"

TArray<FSandboxScene> FSandboxSceneList::Find(const MAssetRegistry& Assets)
{
    TArray<FSandboxScene> Scenes;
    for (const FAssetEntry& Entry : Assets.GetEntries())
    {
        if (Entry.Type != EAssetType::Scene)
        {
            continue;
        }
        // Feature/Name/Name.scene: the feature is the folder that holds the scene's folder
        const FString Feature = FPath::GetFileName(FPath::GetDirectory(FPath::GetDirectory(Entry.SourcePath)));
        Scenes.Add({.Feature = Feature, .Name = FPath::GetBaseFileName(Entry.SourcePath), .Id = Entry.Id});
    }
    Scenes.Sort(
        [](const FSandboxScene& A, const FSandboxScene& B)
    {
        return A.Feature != B.Feature ? A.Feature < B.Feature : A.Name < B.Name;
    });
    return Scenes;
}

int32 FSandboxSceneList::FindByPath(TArrayView<const FSandboxScene> Scenes, FStringView Path)
{
    for (int32 Index = 0; Index < Scenes.Num(); ++Index)
    {
        const FSandboxScene& Scene = Scenes[Index];
        if (Path.Equals(GetPath(Scene), ECaseSensitivity::Insensitive) || Path.Equals(Scene.Name, ECaseSensitivity::Insensitive))
        {
            return Index;
        }
    }
    return IndexNone;
}

FString FSandboxSceneList::GetPath(const FSandboxScene& Scene)
{
    return FString::Format("{}/{}", Scene.Feature, Scene.Name);
}
