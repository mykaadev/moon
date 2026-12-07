#include "PrefabInstancesPanel/Library/FPrefabInstances.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FPrefabCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Components/Data/Components.h"
#include "Documents/MEditorDocument.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MRenderAssets.h"
#include "SceneEditing/MSceneDocument.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

// The steps of the Instances panel that its public functions share
class FPrefabInstancesSteps final
{
public: // Functions
    FPrefabInstancesSteps() = delete;

    /** The prefab the panel shows: the active tab's, or the selected instance's; none when there is neither */
    [[nodiscard]] static FAssetId FindPrefab(MEditor& Editor)
    {
        const MSceneDocument& Active = Editor.GetActiveFile();
        const MAssetRegistry& Assets = Editor.GetApplication().GetAssetRegistry();
        if (Active.IsPrefab())
        {
            const TResult<FAssetEntry> Entry = FAssetCommands::FindAsset(
                FString::Format("{}/{}.{}", Active.GetReference(), Active.GetName(), MPrefabLibrary::FileExtension),
                Assets);
            return Entry.IsOk() ? Entry->Id : FAssetId();
        }
        const MEntity Root = MPrefabLibrary::FindInstanceRoot(Editor.GetSelection());
        return Root.IsValid() ? Root.Get<FPrefabLinkComponent>().Prefab : FAssetId();
    }

    /** The instance roots of Prefab in the scene, by name */
    [[nodiscard]] static TArray<MEntity> FindInstances(MEditor& Editor, FAssetId Prefab)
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

    /** The other scenes that hold instances of the key's prefab, looked up again after a command or a reload */
    static void RefreshOtherScenes(FPrefabInstancesData& Data, MEditor& Editor, const FPrefabInstancesKey& Key)
    {
        const FPrefabInstancesKey ScenesKey{.Prefab = Key.Prefab, .Runs = Key.Runs, .Reloads = Key.Reloads};
        if (Data.ScenesKey == ScenesKey)
        {
            return;
        }
        Data.ScenesKey = ScenesKey;
        const FAssetId Prefab = Key.Prefab;
        Data.OtherScenes.SetNum(0);
        const FString Open = Editor.GetSceneDocument().GetReference();
        for (const FAssetReference& Reference : FAssetCommands::FindReferences(Prefab, Editor.GetAssetContext()))
        {
            const int32 Split = Reference.Where.Find(" \xE2\x80\xBA ");
            const FString Scene = Split >= 0 ? FString(Reference.Where.Left(Split)) : Reference.Where;
            if (Reference.Field != "Prefab" || Scene == Open)
            {
                continue;
            }
            FPrefabSceneCount* Found = nullptr;
            for (FPrefabSceneCount& Count : Data.OtherScenes)
            {
                Found = Count.Scene == Scene ? &Count : Found;
            }
            if (Found == nullptr)
            {
                Data.OtherScenes.Add({.Scene = Scene});
                Found = &Data.OtherScenes.Last();
            }
            ++Found->Count;
        }
    }

    /** The overrides of the instance at Index of the open scene's instances, or nothing when there is no such instance */
    [[nodiscard]] static TArray<FPrefabOverride> GetOverrides(MEditor& Editor, int32 Index)
    {
        const TArray<MEntity> Roots = FindInstances(Editor, FindPrefab(Editor));
        if (!Roots.IsValidIndex(Index))
        {
            return {};
        }
        return FPrefabCommands::ListOverrides(
            Roots[Index], Editor.GetApplication().GetComponentTypes(), Editor.GetApplication().GetPrefabs());
    }

    /** Runs Id on the scene and reports its error; a prefab tab with no unsaved changes then reopens, as its files may have changed */
    static void Run(MEditor& Editor, FStringView Id, const MCommandArguments& Arguments)
    {
        (void)Editor.RunCommandInScene(Id, Arguments);
        Editor.ReopenSavedPrefabs();
    }
};

FPrefabInstancesView FPrefabInstances::GetView(FPrefabInstancesData& Data, MEditor& Editor)
{
    // Made again only when what it shows may have changed
    const FAssetId Prefab = FPrefabInstancesSteps::FindPrefab(Editor);
    const FPrefabInstancesKey Key{
        .Prefab = Prefab,
        .Scene = Editor.GetSceneDocument().GetReference(),
        .Expanded = Data.Expanded,
        .Runs = Editor.GetCommands().GetRunCount(),
        .Changes = Editor.GetTransactions().GetChangeCount(),
        .Reloads = Editor.GetApplication().GetPrefabs().GetForgetCount(),
    };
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
    const FAssetId Prefab = Key.Prefab;
    const FAssetEntry* const Entry = Prefab.IsValid() ? Editor.GetApplication().GetAssetRegistry().Find(Prefab) : nullptr;
    if (Entry == nullptr)
    {
        View.Empty = "Open a prefab (double-click it in the Content Browser) or select an instance to see its "
                     "instances and what each overrides.";
        return View;
    }
    View.Prefab = FPath::GetDirectory(FAssetCommands::GetContentPath(*Entry, Editor.GetApplication().GetAssetRegistry()));

    // The open scene's instances, with their overrides
    const FString SceneName = Editor.GetSceneDocument().IsUntitled() ? FString("Untitled") : Editor.GetSceneDocument().GetReference();
    int32 Count = 0;
    const TArray<MEntity> Roots = FPrefabInstancesSteps::FindInstances(Editor, Prefab);
    for (const MEntity Root : Roots)
    {
        const TArray<FPrefabOverride> Overrides = FPrefabCommands::ListOverrides(
            Root, Editor.GetApplication().GetComponentTypes(), Editor.GetApplication().GetPrefabs());
        FPrefabInstanceView Instance{
            .Name = FString(Root.GetName()),
            .Scene = SceneName,
            .Overrides =
                Overrides.IsEmpty() ? FString("none") : FString::FormatCount(Overrides.Num(), "override", "overrides"),
            .bOverridden = !Overrides.IsEmpty(),
            .Status = FString(Overrides.IsEmpty() ? FStringView("follows the prefab")
                                                  : FStringView("follows the prefab where it did not override")),
            .bInOpenScene = true,
            .bExpanded = Data.Expanded == Root.GetId(),
        };
        if (Instance.bExpanded)
        {
            for (const FPrefabOverride& Override : Overrides)
            {
                Instance.Rows.Add({
                    .Label = Override.Entity == Root
                        ? Override.Path
                        : FString::Format("{} \xE2\x80\xBA {}", Override.Entity.GetName(), Override.Path),
                    .PrefabValue = Override.PrefabValue.IsEmpty() ? FString("none") : Override.PrefabValue,
                    .InstanceValue = Override.InstanceValue,
                });
            }
        }
        View.Instances.Add(MoveTemp(Instance));
        ++Count;
    }

    // Then the other scenes, which show how many they hold
    FPrefabInstancesSteps::RefreshOtherScenes(Data, Editor, Key);
    for (const FPrefabSceneCount& Scene : Data.OtherScenes)
    {
        View.Instances.Add({
            .Name = FString::FormatCount(Scene.Count, "instance", "instances"),
            .Scene = Scene.Scene,
            .Overrides = "\xE2\x80\x94",
            .Status = "not open: open the scene to see its overrides",
        });
        Count += Scene.Count;
    }
    const int32 Scenes = (Roots.IsEmpty() ? 0 : 1) + Data.OtherScenes.Num();
    View.Summary = FString::Format(
        "{} in {} \xC2\xB7 overrides are kept per instance", Count, FString::FormatCount(Scenes, "scene", "scenes"));
    return View;
}

void FPrefabInstances::ToggleExpanded(FPrefabInstancesData& Data, MEditor& Editor, int32 Index)
{
    const TArray<MEntity> Roots = FPrefabInstancesSteps::FindInstances(Editor, FPrefabInstancesSteps::FindPrefab(Editor));
    if (Roots.IsValidIndex(Index))
    {
        Data.Expanded = Data.Expanded == Roots[Index].GetId() ? FEntityId() : Roots[Index].GetId();
    }
}

void FPrefabInstances::Select(FPrefabInstancesData&, MEditor& Editor, int32 Index)
{
    const TArray<MEntity> Roots = FPrefabInstancesSteps::FindInstances(Editor, FPrefabInstancesSteps::FindPrefab(Editor));
    if (Roots.IsValidIndex(Index) && !Editor.IsPlaying())
    {
        Editor.ActivateDocument(0);
        Editor.Select(Roots[Index]);
    }
}

void FPrefabInstances::Revert(FPrefabInstancesData&, MEditor& Editor, int32 Index, int32 Row)
{
    const TArray<FPrefabOverride> Overrides = FPrefabInstancesSteps::GetOverrides(Editor, Index);
    if (!Overrides.IsValidIndex(Row))
    {
        return;
    }
    const FPrefabOverride& Override = Overrides[Row];
    const FString Entity = FWorldCommands::GetReference(Override.Entity);

    // A component the prefab does not have goes; any other value takes the prefab's
    if (Override.PrefabValue.IsEmpty() && !Override.Path.Contains("."))
    {
        FPrefabInstancesSteps::Run(Editor, "component.remove", MCommandArguments().Set("entity", Entity).Set("component", Override.Path));
        return;
    }
    FPrefabInstancesSteps::Run(Editor, "prefab.revert", MCommandArguments().Set("entity", Entity).Set("path", Override.Path));
}

void FPrefabInstances::Apply(FPrefabInstancesData&, MEditor& Editor, int32 Index, int32 Row)
{
    const TArray<FPrefabOverride> Overrides = FPrefabInstancesSteps::GetOverrides(Editor, Index);
    if (!Overrides.IsValidIndex(Row))
    {
        return;
    }
    const FPrefabOverride& Override = Overrides[Row];
    const MCommandArguments Arguments = MCommandArguments().Set("entity", FWorldCommands::GetReference(Override.Entity));
    FPrefabInstancesSteps::Run(Editor, "prefab.apply",
        Override.PrefabValue.IsEmpty() && !Override.Path.Contains(".")
            ? Arguments
            : MCommandArguments(Arguments).Set("path", Override.Path));
}
