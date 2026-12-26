#include "Editor/PrefabInstancesPanel/Libraries/LPrefabInstancesLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LPrefabCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

FPrefabInstancesView LPrefabInstancesLibrary::GetView(FPrefabInstancesData& Data, MEditor& Editor)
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

FPrefabInstancesView LPrefabInstancesLibrary::MakeView(FPrefabInstancesData& Data, MEditor& Editor, const FPrefabInstancesKey& Key)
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
    const TArray<FEntity> Roots = FindInstances(Editor, Prefab);
    for (const FEntity Root : Roots)
    {
        const TArray<FPrefabOverride> Overrides = LPrefabCommandsLibrary::ListOverrides(
            Root, Editor.GetApplication().GetComponentTypes(), Editor.GetApplication().GetSubsystem<SPrefabLibrarySubsystem>());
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

void LPrefabInstancesLibrary::ToggleExpanded(FPrefabInstancesData& Data, MEditor& Editor, int32 Index)
{
    const TArray<FEntity> Roots = FindInstances(Editor, FindPrefab(Editor));
    if (Roots.IsValidIndex(Index))
    {
        Data.Expanded = Data.Expanded == Roots[Index].GetId() ? FEntityId() : Roots[Index].GetId();
    }
}

void LPrefabInstancesLibrary::Select(FPrefabInstancesData&, MEditor& Editor, int32 Index)
{
    const TArray<FEntity> Roots = FindInstances(Editor, FindPrefab(Editor));
    if (Roots.IsValidIndex(Index) && !Editor.IsPlaying())
    {
        Editor.ActivateDocument(0);
        Editor.Select(Roots[Index]);
    }
}

void LPrefabInstancesLibrary::Revert(FPrefabInstancesData&, MEditor& Editor, int32 Index, int32 Row)
{
    const TArray<FPrefabOverride> Overrides = GetOverrides(Editor, Index);
    if (!Overrides.IsValidIndex(Row))
    {
        return;
    }
    const FPrefabOverride& Override = Overrides[Row];
    const FString Entity = LWorldCommandsLibrary::GetReference(Override.Entity);

    // A component the prefab does not have goes; any other value takes the prefab's
    if (Override.PrefabValue.IsEmpty() && !Override.Path.Contains("."))
    {
        Run(Editor, "component.remove", FCommandArguments().SetArgument("entity", Entity).SetArgument("component", Override.Path));
        return;
    }
    Run(Editor, "prefab.revert", FCommandArguments().SetArgument("entity", Entity).SetArgument("path", Override.Path));
}

void LPrefabInstancesLibrary::Apply(FPrefabInstancesData&, MEditor& Editor, int32 Index, int32 Row)
{
    const TArray<FPrefabOverride> Overrides = GetOverrides(Editor, Index);
    if (!Overrides.IsValidIndex(Row))
    {
        return;
    }
    const FPrefabOverride& Override = Overrides[Row];
    const FCommandArguments Arguments = FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Override.Entity));
    Run(Editor, "prefab.apply",
        Override.PrefabValue.IsEmpty() && !Override.Path.Contains(".")
            ? Arguments
            : FCommandArguments(Arguments).SetArgument("path", Override.Path));
}

FAssetId LPrefabInstancesLibrary::FindPrefab(MEditor& Editor)
{
    if (const MSceneDocument& Active = Editor.GetActiveFile(); Active.IsPrefab())
    {
        return Active.GetAssetId();
    }
    const FEntity Root = SPrefabLibrarySubsystem::FindInstanceRoot(Editor.GetSelection());
    return Root.IsValid() ? Root.GetComponent<CPrefabLinkComponent>().Prefab : FAssetId();
}

TArray<FEntity> LPrefabInstancesLibrary::FindInstances(MEditor& Editor, FAssetId Prefab)
{
    TArray<FEntity> Roots;
    Editor.GetSceneDocument().GetWorld().Each<CPrefabLinkComponent>([&Roots, Prefab](FEntity Entity, const CPrefabLinkComponent& Link)
    {
        if (Link.Prefab == Prefab && Link.Path.IsEmpty())
        {
            Roots.Add(Entity);
        }
    });
    Roots.Sort([](const FEntity& A, const FEntity& B)
    {
        return A.GetName() != B.GetName() ? A.GetName() < B.GetName() : A.GetNumber() < B.GetNumber();
    });
    return Roots;
}

FPrefabScenesKey LPrefabInstancesLibrary::MakeScenesKey(MEditor& Editor)
{
    FPrefabScenesKey Key;
    Key.Prefab = FindPrefab(Editor);
    Key.Scene = Editor.GetSceneDocument().GetAssetId();
    Key.Scans = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetScanCount();
    Key.Reloads = Editor.GetApplication().GetSubsystem<SPrefabLibrarySubsystem>().GetForgetCount();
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

void LPrefabInstancesLibrary::RefreshOtherScenes(FPrefabInstancesData& Data, MEditor& Editor, const FPrefabScenesKey& Key)
{
    if (Data.ScenesKey == Key)
    {
        return;
    }
    Data.ScenesKey = Key;
    Data.OtherScenes.SetNum(0);
    for (const FAssetReference& Reference : LAssetCommandsLibrary::FindUsers(Key.Prefab, Editor.GetAuthoringContext()).References)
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

TArray<FPrefabOverride> LPrefabInstancesLibrary::GetOverrides(MEditor& Editor, int32 Index)
{
    const TArray<FEntity> Roots = FindInstances(Editor, FindPrefab(Editor));
    if (!Roots.IsValidIndex(Index))
    {
        return {};
    }
    return LPrefabCommandsLibrary::ListOverrides(
        Roots[Index], Editor.GetApplication().GetComponentTypes(), Editor.GetApplication().GetSubsystem<SPrefabLibrarySubsystem>());
}

void LPrefabInstancesLibrary::Run(MEditor& Editor, FStringView Id, const FCommandArguments& Arguments)
{
    (void)Editor.RunCommandInScene(Id, Arguments);
    Editor.ReopenSavedPrefabs();
}
