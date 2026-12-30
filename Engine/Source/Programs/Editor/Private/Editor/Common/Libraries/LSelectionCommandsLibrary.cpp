#include "Editor/Common/Libraries/LSelectionCommandsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/Common/Libraries/LEntityIconsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Objects/MWorld.h"

void LSelectionCommandsLibrary::Register(MEditor& Editor, MCommandRegistry& Commands)
{
    RegisterSelecting(Editor, Commands);
    RegisterVisibility(Editor, Commands);
}

void LSelectionCommandsLibrary::Add(MEditor& Editor, MCommandRegistry& Commands, FStringView Id, FStringView Title, FStringView Description,
    FStringView Shortcut, bool bNeedsSelection, TFunction<FString()> Run)
{
    FCommandDesc Command(Id, Title);
    Command.Category = "Select";
    Command.Description = FString(Description);
    Command.Shortcut = FString(Shortcut);
    if (bNeedsSelection)
    {
        Command.RunsWhen = "while an entity is selected";
        Command.CanRun = [&Editor]()
        {
            return Editor.GetSelection().IsValid();
        };
    }
    Command.Run = [Run = MoveTemp(Run)](const FCommandArguments&)
    {
        return FCommandResult(Run());
    };
    Commands.Register(MoveTemp(Command));
}

void LSelectionCommandsLibrary::RegisterSelecting(MEditor& Editor, MCommandRegistry& Commands)
{
    Add(Editor, Commands, "select.all", "Select All", "Selects every entity.", "Ctrl A", false, [&Editor]()
    {
        const TArray<FEntity> Every = GetAll(Editor);
        Editor.GetSelected().SelectMany(Every);
        return FString();
    });
    Add(Editor, Commands, "select.none", "Select None", "Selects nothing.", "Ctrl Shift A", false, [&Editor]()
    {
        Editor.Select(FEntity());
        return FString();
    });
    Add(Editor, Commands, "select.invert", "Invert Selection", "Selects every entity that is not selected now.", "Ctrl I", false, [&Editor]()
    {
        TArray<FEntity> Others;
        for (const FEntity Entity : GetAll(Editor))
        {
            if (!Editor.IsSelected(Entity))
            {
                Others.Add(Entity);
            }
        }
        Editor.GetSelected().SelectMany(Others);
        return FString();
    });
    Add(Editor, Commands, "select.previous", "Previous Selection", "Selects what was selected before.", "Ctrl Alt Z", false, [&Editor]()
    {
        return FString(Editor.GetSelected().Step(false, Editor.GetShownWorld()) ? FStringView() : FStringView("No earlier selection."));
    });
    Add(Editor, Commands, "select.next", "Next Selection", "Selects again what Previous Selection left.", "Ctrl Alt Y", false, [&Editor]()
    {
        return FString(Editor.GetSelected().Step(true, Editor.GetShownWorld()) ? FStringView() : FStringView("No later selection."));
    });

    FCommandDesc Named("entity.select", "Select Entities");
    Named.Category = "Select";
    Named.Description = "Selects entities of the world that shows, in place of what was selected. The last one is the primary.";
    Named.Inputs.Add(FCommandInput::MakeRequired("entities", "entities", "Their names, # and their numbers, or their ids, with commas between"));
    Named.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return SelectNamed(Editor, Arguments);
    };
    Commands.Register(MoveTemp(Named));

    FCommandDesc Same("select.same", "Select Same");
    Same.Category = "Select";
    Same.Description = "Selects every entity of the same type as the selected one, or with the same asset.";
    Same.Inputs.Add(FCommandInput::MakeRequired("by", "type | asset", "What they share"));
    Same.RunsWhen = "while an entity is selected";
    Same.CanRun = [&Editor]()
    {
        return Editor.GetSelection().IsValid();
    };
    Same.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return SelectSame(Editor, Arguments);
    };
    Commands.Register(MoveTemp(Same));
}

void LSelectionCommandsLibrary::RegisterVisibility(MEditor& Editor, MCommandRegistry& Commands)
{
    Add(Editor, Commands, "view.hide", "Hide", "Hides the selected entities in the editor, or shows them again. The game draws them.", "H", true,
        [&Editor]()
    {
        return ToggleHidden(Editor);
    });
    Add(Editor, Commands, "view.isolate", "Isolate", "Hides everything but the selected entities, in the editor only.", "Shift H", true,
        [&Editor]()
    {
        Isolate(Editor);
        return FString("Only the selection shows. Alt H shows everything.");
    });
    Add(Editor, Commands, "view.showAll", "Show All", "Shows every entity that the editor hides.", "Alt H", false, [&Editor]()
    {
        Editor.GetMarks().HideOnly(Editor.GetShownWorld(), {});
        return FString();
    });
    Add(Editor, Commands, "view.lock", "Lock", "Keeps a click in the viewport from selecting these entities, or lets it again.", "", true,
        [&Editor]()
    {
        return ToggleLocked(Editor);
    });
}

TArray<FEntity> LSelectionCommandsLibrary::GetAll(MEditor& Editor)
{
    TArray<FEntity> Entities;
    Editor.GetShownWorld().Each<CNameComponent>([&Entities](FEntity Entity, const CNameComponent&)
    {
        if (!Entity.HasComponent<CSceneSettingsComponent>() && !Entity.HasComponent<CGeneratedComponent>())
        {
            Entities.Add(Entity);
        }
    });
    return Entities;
}

TResult<FCommandResult> LSelectionCommandsLibrary::SelectNamed(MEditor& Editor, const FCommandArguments& Arguments)
{
    TArray<FEntity> Found;
    for (const FString& Name : Arguments.GetArgument("entities").Split(",", true))
    {
        const TResult<FEntity> Entity = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), Name.View().TrimStartAndEnd());
        ENGINE_RETURN_IF_ERROR(Entity);
        Found.Remove(*Entity);
        Found.Add(*Entity);
    }
    Editor.GetSelected().SelectMany(Found);
    return FCommandResult(FString::Format("Selected {}.", FString::FormatCount(Found.Num(), "entity", "entities")));
}

TResult<FCommandResult> LSelectionCommandsLibrary::SelectSame(MEditor& Editor, const FCommandArguments& Arguments)
{
    const FString& By = Arguments.GetArgument("by");
    const FEntity Selected = Editor.GetSelection();
    if (By != "type" && By != "asset")
    {
        return MakeError("--by must be type or asset.");
    }
    const bool bAsset = By == "asset";
    const TResult<FAssetId> Asset = bAsset ? LAssetPlacementLibrary::FindAssetOf(Editor, Selected) : TResult<FAssetId>(FAssetId());
    ENGINE_RETURN_IF_ERROR(Asset);
    TArray<FEntity> Found;
    for (const FEntity Entity : GetAll(Editor))
    {
        const TResult<FAssetId> Theirs = bAsset ? LAssetPlacementLibrary::FindAssetOf(Editor, Entity) : TResult<FAssetId>(FAssetId());
        const bool bSame = bAsset ? Theirs.IsOk() && *Theirs == *Asset : LEntityIconsLibrary::GetName(Editor, Entity) == LEntityIconsLibrary::GetName(Editor, Selected);
        if (bSame && Entity != Selected)
        {
            Found.Add(Entity);
        }
    }
    Found.Add(Selected);
    Editor.GetSelected().SelectMany(Found);
    return FCommandResult(FString::Format("Selected {}.", FString::FormatCount(Found.Num(), "entity", "entities")));
}

FString LSelectionCommandsLibrary::ToggleHidden(MEditor& Editor)
{
    const TArray<FEntity> Selected = Editor.GetSelectedEntities();
    const bool bHide = Selected.ContainsByPredicate([&Editor](FEntity Entity)
    {
        return !Editor.GetMarks().IsHidden(Entity);
    });
    for (const FEntity Entity : Selected)
    {
        Editor.GetMarks().SetHidden(Entity, bHide);
    }
    return FString();
}

void LSelectionCommandsLibrary::Isolate(MEditor& Editor)
{
    // A parent hides its children, so what is over a selected entity stays
    TSet<uint32> Selected;
    TSet<uint32> Above;
    for (const FEntity Entity : Editor.GetSelectedEntities())
    {
        Selected.Add(Entity.GetNumber());

        // What is over a parent that is known was added with it
        FEntity Parent = Entity.GetParent();
        while (Parent.IsValid() && Above.Add(Parent.GetNumber()))
        {
            Parent = Parent.GetParent();
        }
    }
    const auto IsInSelected = [&Selected](FEntity Entity)
    {
        while (Entity.IsValid() && !Selected.Contains(Entity.GetNumber()))
        {
            Entity = Entity.GetParent();
        }
        return Entity.IsValid();
    };
    TArray<FEntity> Hidden;
    for (const FEntity Entity : GetAll(Editor))
    {
        if (!Above.Contains(Entity.GetNumber()) && !IsInSelected(Entity))
        {
            Hidden.Add(Entity);
        }
    }
    Editor.GetMarks().HideOnly(Editor.GetShownWorld(), Hidden);
}

FString LSelectionCommandsLibrary::ToggleLocked(MEditor& Editor)
{
    const TArray<FEntity> Selected = Editor.GetSelectedEntities();
    const bool bLock = Selected.ContainsByPredicate([&Editor](FEntity Entity)
    {
        return !Editor.GetMarks().IsLocked(Entity);
    });
    for (const FEntity Entity : Selected)
    {
        Editor.GetMarks().SetLocked(Entity, bLock);
    }
    return FString(bLock ? FStringView("Locked: the viewport cannot pick it. The Outliner still can.") : FStringView("Unlocked."));
}

void LSelectionCommandsLibrary::AddSelectMenu(TArray<FMenuItem>& Items, MEditor& Editor)
{
    Items.Add(LMenusLibrary::SubmenuBegin("Select"));
    Items.Add(LMenusLibrary::Command(Editor, "select.all", {}, "All"));
    Items.Add(LMenusLibrary::Command(Editor, "select.none", {}, "None"));
    Items.Add(LMenusLibrary::Command(Editor, "select.invert", {}, "Invert"));
    Items.Add(LMenusLibrary::Separator());
    Items.Add(Editor.GetSelected().CanStep(false) ? LMenusLibrary::Command(Editor, "select.previous", {}, "Previous")
                                             : LMenusLibrary::Unavailable("Previous", "No earlier selection."));
    Items.Add(Editor.GetSelected().CanStep(true) ? LMenusLibrary::Command(Editor, "select.next", {}, "Next")
                                            : LMenusLibrary::Unavailable("Next", "No later selection."));
    Items.Add(LMenusLibrary::SubmenuEnd());
}

void LSelectionCommandsLibrary::AddEntityItems(TArray<FMenuItem>& Items, MEditor& Editor)
{
    const FEntity Selected = Editor.GetSelection();
    const bool bSelected = Selected.IsValid();
    Items.Add(LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "entity.group"), bSelected));
    FMenuItem Ungroup = LMenusLibrary::Command(Editor, "entity.ungroup");
    if (bSelected && Selected.GetChildren().IsEmpty())
    {
        Ungroup.bEnabled = false;
        Ungroup.Tooltip = FString::Format("{} has no children to ungroup.", Selected.GetName());
    }
    Items.Add(LMenusLibrary::ForSelection(MoveTemp(Ungroup), bSelected));
    Items.Add(LMenusLibrary::SubmenuBegin("Select Same", bSelected));
    Items.Add(LMenusLibrary::Command(Editor, "select.same", FCommandArguments().SetArgument("by", "type"), "Type"));
    Items.Add(LMenusLibrary::Command(Editor, "select.same", FCommandArguments().SetArgument("by", "asset"), "Asset"));
    Items.Add(LMenusLibrary::SubmenuEnd());
    AddVisibilityMenu(Items, Editor);
}

void LSelectionCommandsLibrary::AddVisibilityMenu(TArray<FMenuItem>& Items, MEditor& Editor)
{
    const FEntity Selected = Editor.GetSelection();
    const bool bSelected = Selected.IsValid();
    Items.Add(LMenusLibrary::SubmenuBegin("Visibility"));
    FMenuItem Hide = LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "view.hide"), bSelected);
    Hide.bChecked = bSelected && Editor.GetMarks().IsHidden(Selected);
    Items.Add(MoveTemp(Hide));
    Items.Add(LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "view.isolate"), bSelected));
    Items.Add(LMenusLibrary::Command(Editor, "view.showAll"));
    FMenuItem Lock = LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "view.lock"), bSelected);
    Lock.bChecked = bSelected && Editor.GetMarks().IsLocked(Selected);
    Items.Add(MoveTemp(Lock));
    Items.Add(LMenusLibrary::SubmenuEnd());
}
