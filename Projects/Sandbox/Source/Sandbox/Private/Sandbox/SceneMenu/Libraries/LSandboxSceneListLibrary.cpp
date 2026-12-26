#include "Sandbox/SceneMenu/Libraries/LSandboxSceneListLibrary.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

TArray<FSandboxScene> LSandboxSceneListLibrary::Find(const MAssetRegistry& Assets)
{
    TArray<FSandboxScene> Scenes;
    for (const FAssetEntry& Entry : Assets.GetEntries())
    {
        if (Entry.Type != FWorldAssetTypes::Scene)
        {
            continue;
        }
        // Scenes/Feature/Name.asset: the feature is the folder that holds the scene
        const FString Feature = LPathLibrary::GetFileName(LPathLibrary::GetDirectory(Entry.File));
        Scenes.Add(FSandboxScene(Feature, LPathLibrary::GetBaseFileName(Entry.File), Entry.Id));
    }
    Scenes.Sort(
        [](const FSandboxScene& A, const FSandboxScene& B)
    {
        return A.Feature != B.Feature ? A.Feature < B.Feature : A.Name < B.Name;
    });
    return Scenes;
}

int32 LSandboxSceneListLibrary::FindByPath(TArrayView<const FSandboxScene> Scenes, FStringView Path)
{
    for (int32 Index = 0; Index < Scenes.Num(); ++Index)
    {
        if (Path.Equals(GetPath(Scenes[Index]), ECaseSensitivity::Insensitive))
        {
            return Index;
        }
    }
    return IndexNone;
}

FString LSandboxSceneListLibrary::GetPath(const FSandboxScene& Scene)
{
    return FString::Format("{}/{}", Scene.Feature, Scene.Name);
}
