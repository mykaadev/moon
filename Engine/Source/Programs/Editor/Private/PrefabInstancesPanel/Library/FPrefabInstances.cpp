#include "PrefabInstancesPanel/Library/FPrefabInstances.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FPrefabCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Components/Data/Components.h"
#include "Documents/MEditorDocument.h"
#include "MEditor.h"
#include "Prefabs/MPrefabLibrary.h"
#include "SceneEditing/MSceneDocument.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

FPrefabInstancesView FPrefabInstances::GetView(FPrefabInstancesData& Data, MEditor& Editor)
{
    // Made again only when what it shows may have changed
    FPrefabInstancesKey Key;
    Key.Scenes = MakeScenesKey(Editor);
    Key.Expanded = Data.Expanded;
    Key.SceneChanges = Editor.GetDocuments()[0]->GetTransactions().GetChangeCount();
    if (Data.ViewKey != Key)
    {
        Data.View = MakeView(Data, Editor, Key);
        Data.ViewKey = Key;
    }
    return Data.View;
}

FPrefabInstancesView FPrefabInstances::MakeView(FPrefabInstancesData& Data, MEditor& Editor, const FPrefabInstancesKey& Key)
{
    FPrefabInstancesView View;
    const FAssetId Prefab = Key.Scenes.Prefab;
    const FAssetEntry* const Entry = Prefab.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Prefab) : nullptr;
    if (Entry == nullptr)
    {
        View.Empty = "Open a prefab (double-click it in the Content Browser) or select an instance to see its "
                     "instances and what each overrides.";
        return View;
    }
    View.Prefab = MAssetRegistry::GetDisplayName(*Entry);

    // The open scene's instances, with their overrides
    const FString SceneName = Editor.GetSceneDocument().IsUntitled() ? FString("Untitled") : Editor.GetSceneDocument().GetName();
    int32 Count = 0;
    const TArray<MEntity> Roots = FindInstances(Editor, Prefab);
    for (const MEntity Root : Roots)
    {
        const TArray<FPrefabOverride> Overrides = FPrefabCommands::ListOverrides(
            Root, Editor.GetApplication().GetComponentTypes(), Editor.GetApplication().GetSubsystem<MPrefabLibrary>());
        FPrefabInstanceView Instance;
        Instance.Name = FString(Root.GetName());
        Instance.Scene = SceneName;
        Instance.Overrides =
            Overrides.IsEmpty() ? FString("none") : FString::FormatCount(Overrides.Num(), "override", "overrides");
        Instance.bOverridden = !Overrides.IsEmpty();
        Instance.Status = FString(Overrides.IsEmpty() ? FStringView("follows the prefab")
                                                      : FStringView("follows the prefab where it did not override"));
        Instance.bInOpenScene = true;
        Instance.bExpanded = Data.Expanded == Root.GetId();
        if (Instance.bExpanded)
        {
            for (const FPrefabOverride& Override : Overrides)
            {
                FPrefabOverrideView Row;
                Row.Label = Override.Entity == Root
                    ? Override.Path
                    : FString::Format("{} \xE2\x80\xBA {}", Override.Entity.GetName(), Override.Path);
                Row.PrefabValue = Override.PrefabValue.IsEmpty() ? FString("none") : Override.PrefabValue;
                Row.InstanceValue = Override.InstanceValue;
                Instance.Rows.Add(MoveTemp(Row));
            }
        }
        View.Instances.Add(MoveTemp(Instance));
        ++Count;
    }

    // Then the other scenes, which show how many they hold
    RefreshOtherScenes(Data, Editor, Key.Scenes);
    for (const FPrefabSceneCount& Scene : Data.OtherScenes)
    {
        FPrefabInstanceView Instances;
        Instances.Name = FString::FormatCount(Scene.Count, "instance", "instances");
        Instances.Scene = Scene.Scene;
        Instances.Overrides = "\xE2\x80\x94";
        Instances.Status = "not open: open the scene to see its overrides";
        View.Instances.Add(MoveTemp(Instances));
        Count += Scene.Count;
    }
    const int32 Scenes = (Roots.IsEmpty() ? 0 : 1) + Data.OtherScenes.Num();
    View.Summary = FString::Format(
        "{} in {} \xC2\xB7 overrides are kept per instance", Count, FString::FormatCount(Scenes, "scene", "scenes"));
    return View;
}

void FPrefabInstances::ToggleExpanded(FPrefabInstancesData& Data, MEditor& Editor, int32 Index)
{
    const TArray<MEntity> Roots = FindInstances(Editor, FindPrefab(Editor));
    if (Roots.IsValidIndex(Index))
    {
        Data.Expanded = Data.Expanded == Roots[Index].GetId() ? FEntityId() : Roots[Index].GetId();
    }
}

void FPrefabInstances::Select(FPrefabInstancesData&, MEditor& Editor, int32 Index)
{
    const TArray<MEntity> Roots = FindInstances(Editor, FindPrefab(Editor));
    if (Roots.IsValidIndex(Index) && !Editor.IsPlaying())
    {
        Editor.ActivateDocument(0);
        Editor.Select(Roots[Index]);
    }
}

void FPrefabInstances::Revert(FPrefabInstancesData&, MEditor& Editor, int32 Index, int32 Row)
{
    const TArray<FPrefabOverride> Overrides = GetOverrides(Editor, Index);
    if (!Overrides.IsValidIndex(Row))
    {
        return;
    }
    const FPrefabOverride& Override = Overrides[Row];
    const FString Entity = FWorldCommands::GetReference(Override.Entity);

    // A component the prefab does not have goes; any other value takes the prefab's
    if (Override.PrefabValue.IsEmpty() && !Override.Path.Contains("."))
    {
        Run(Editor, "component.remove", MCommandArguments().SetArgument("entity", Entity).SetArgument("component", Override.Path));
        return;
    }
    Run(Editor, "prefab.revert", MCommandArguments().SetArgument("entity", Entity).SetArgument("path", Override.Path));
}

void FPrefabInstances::Apply(FPrefabInstancesData&, MEditor& Editor, int32 Index, int32 Row)
{
    const TArray<FPrefabOverride> Overrides = GetOverrides(Editor, Index);
    if (!Overrides.IsValidIndex(Row))
    {
        return;
    }
    const FPrefabOverride& Override = Overrides[Row];
    const MCommandArguments Arguments = MCommandArguments().SetArgument("entity", FWorldCommands::GetReference(Override.Entity));
    Run(Editor, "prefab.apply",
        Override.PrefabValue.IsEmpty() && !Override.Path.Contains(".")
            ? Arguments
            : MCommandArguments(Arguments).SetArgument("path", Override.Path));
}

FAssetId FPrefabInstances::FindPrefab(MEditor& Editor)
{
    if (const MSceneDocument& Active = Editor.GetActiveFile(); Active.IsPrefab())
    {
        return Active.GetAssetId();
    }
    const MEntity Root = MPrefabLibrary::FindInstanceRoot(Editor.GetSelection());
    return Root.IsValid() ? Root.GetComponent<FPrefabLinkComponent>().Prefab : FAssetId();
}

TArray<MEntity> FPrefabInstances::FindInstances(MEditor& Editor, FAssetId Prefab)
{
    TArray<MEntity> Roots;
    Editor.GetSceneDocument().GetWorld().Each<FPrefabLinkComponent>([&Roots, Prefab](MEntity Entity, const FPrefabLinkComponent& Link)
    {
        if (Link.Prefab == Prefab && Link.Path.IsEmpty())
        {
            Roots.Add(Entity);
        }
    });
    Roots.Sort([](const MEntity& A, const MEntity& B)
    {
        return A.GetName() != B.GetName() ? A.GetName() < B.GetName() : A.GetNumber() < B.GetNumber();
    });
    return Roots;
}

FPrefabScenesKey FPrefabInstances::MakeScenesKey(MEditor& Editor)
{
    FPrefabScenesKey Key;
    Key.Prefab = FindPrefab(Editor);
    Key.Scene = Editor.GetSceneDocument().GetAssetId();
    Key.Scans = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetScanCount();
    Key.Reloads = Editor.GetApplication().GetSubsystem<MPrefabLibrary>().GetForgetCount();
    Key.Tabs = Editor.GetDocumentSerial();

    // The scene, the first, lists its own instances, and a prefab holds none of itself
    const TArray<MEditorDocument*> Documents = Editor.GetDocuments();
    for (int32 Index = 1; Index < Documents.Num(); ++Index)
    {
        if (Documents[Index]->GetFile().GetAssetId() != Key.Prefab)
        {
            Key.PrefabChanges.Add(Documents[Index]->GetTransactions().GetChangeCount());
        }
    }
    return Key;
}

void FPrefabInstances::RefreshOtherScenes(FPrefabInstancesData& Data, MEditor& Editor, const FPrefabScenesKey& Key)
{
    if (Data.ScenesKey == Key)
    {
        return;
    }
    Data.ScenesKey = Key;
    Data.OtherScenes.SetNum(0);
    for (const FAssetReference& Reference : FAssetCommands::FindUsers(Key.Prefab, Editor.GetAuthoringContext()).References)
    {
        const FAssetEntry* const Holder = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Reference.Holder);
        if (Reference.Field != "Prefab" || Holder == nullptr || (Key.Scene.IsValid() && Reference.Holder == Key.Scene))
        {
            continue;
        }
        const FString Scene = MAssetRegistry::GetDisplayName(*Holder);
        FPrefabSceneCount* Found = nullptr;
        for (FPrefabSceneCount& Count : Data.OtherScenes)
        {
            Found = Count.Scene == Scene ? &Count : Found;
        }
        if (Found == nullptr)
        {
            Data.OtherScenes.Add(FPrefabSceneCount());
            Found = &Data.OtherScenes.Last();
            Found->Scene = Scene;
        }
        ++Found->Count;
    }
}

TArray<FPrefabOverride> FPrefabInstances::GetOverrides(MEditor& Editor, int32 Index)
{
    const TArray<MEntity> Roots = FindInstances(Editor, FindPrefab(Editor));
    if (!Roots.IsValidIndex(Index))
    {
        return {};
    }
    return FPrefabCommands::ListOverrides(
        Roots[Index], Editor.GetApplication().GetComponentTypes(), Editor.GetApplication().GetSubsystem<MPrefabLibrary>());
}

void FPrefabInstances::Run(MEditor& Editor, FStringView Id, const MCommandArguments& Arguments)
{
    (void)Editor.RunCommandInScene(Id, Arguments);
    Editor.ReopenSavedPrefabs();
}
