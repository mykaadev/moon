#include "Common/Library/FSelectionCommands.h"

#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FEntityIcons.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "Menus/Library/FMenus.h"

void FSelectionCommands::Register(MEditor& Editor, MCommands& Commands)
{
    RegisterSelecting(Editor, Commands);
    RegisterVisibility(Editor, Commands);
}

void FSelectionCommands::Add(MEditor& Editor, MCommands& Commands, FStringView Id, FStringView Title, FStringView Description,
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
    Command.Run = [Run = MoveTemp(Run)](const MCommandArguments&)
    {
        return FCommandResult(Run());
    };
    Commands.Register(MoveTemp(Command));
}

void FSelectionCommands::RegisterSelecting(MEditor& Editor, MCommands& Commands)
{
    Add(Editor, Commands, "select.all", "Select All", "Selects every entity.", "Ctrl A", false, [&Editor]()
    {
        const TArray<MEntity> Every = GetAll(Editor);
        Editor.SelectMany(Every);
        return FString();
    });
    Add(Editor, Commands, "select.none", "Select None", "Selects nothing.", "Ctrl Shift A", false, [&Editor]()
    {
        Editor.Select(MEntity());
        return FString();
    });
    Add(Editor, Commands, "select.invert", "Invert Selection", "Selects every entity that is not selected now.", "Ctrl I", false, [&Editor]()
    {
        TArray<MEntity> Others;
        for (const MEntity Entity : GetAll(Editor))
        {
            if (!Editor.IsSelected(Entity))
            {
                Others.Add(Entity);
            }
        }
        Editor.SelectMany(Others);
        return FString();
    });
    Add(Editor, Commands, "select.previous", "Previous Selection", "Selects what was selected before.", "Ctrl Alt Z", false, [&Editor]()
    {
        return FString(Editor.StepSelection(false) ? FStringView() : FStringView("No earlier selection."));
    });
    Add(Editor, Commands, "select.next", "Next Selection", "Selects again what Previous Selection left.", "Ctrl Alt Y", false, [&Editor]()
    {
        return FString(Editor.StepSelection(true) ? FStringView() : FStringView("No later selection."));
    });

    FCommandDesc Named("entity.select", "Select Entities");
    Named.Category = "Select";
    Named.Description = "Selects entities of the world that shows, in place of what was selected. The last one is the primary.";
    Named.Inputs.Add(FCommandInput::MakeRequired("entities", "entities", "Their names, # and their numbers, or their ids, with commas between"));
    Named.Run = [&Editor](const MCommandArguments& Arguments)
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
    Same.Run = [&Editor](const MCommandArguments& Arguments)
    {
        return SelectSame(Editor, Arguments);
    };
    Commands.Register(MoveTemp(Same));
}

void FSelectionCommands::RegisterVisibility(MEditor& Editor, MCommands& Commands)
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
        Editor.HideOnly({});
        return FString();
    });
    Add(Editor, Commands, "view.lock", "Lock", "Keeps a click in the viewport from selecting these entities, or lets it again.", "", true,
        [&Editor]()
    {
        return ToggleLocked(Editor);
    });
}

TArray<MEntity> FSelectionCommands::GetAll(MEditor& Editor)
{
    TArray<MEntity> Entities;
    Editor.GetShownWorld().Each<FNameComponent>([&Entities](MEntity Entity, const FNameComponent&)
    {
        if (!Entity.HasComponent<FSceneSettingsComponent>() && !Entity.HasComponent<FGeneratedComponent>())
        {
            Entities.Add(Entity);
        }
    });
    return Entities;
}

TResult<FCommandResult> FSelectionCommands::SelectNamed(MEditor& Editor, const MCommandArguments& Arguments)
{
    TArray<MEntity> Found;
    for (const FString& Name : Arguments.GetArgument("entities").Split(",", true))
    {
        const TResult<MEntity> Entity = FWorldCommands::FindEntity(Editor.GetShownWorld(), Name.View().TrimStartAndEnd());
        ENGINE_RETURN_IF_ERROR(Entity);
        Found.Remove(*Entity);
        Found.Add(*Entity);
    }
    Editor.SelectMany(Found);
    return FCommandResult(FString::Format("Selected {}.", FString::FormatCount(Found.Num(), "entity", "entities")));
}

TResult<FCommandResult> FSelectionCommands::SelectSame(MEditor& Editor, const MCommandArguments& Arguments)
{
    const FString& By = Arguments.GetArgument("by");
    const MEntity Selected = Editor.GetSelection();
    if (By != "type" && By != "asset")
    {
        return MakeError("--by must be type or asset.");
    }
    const bool bAsset = By == "asset";
    const TResult<FAssetId> Asset = bAsset ? FAssetPlacement::FindAssetOf(Editor.GetApplication(), Selected) : TResult<FAssetId>(FAssetId());
    ENGINE_RETURN_IF_ERROR(Asset);
    TArray<MEntity> Found;
    for (const MEntity Entity : GetAll(Editor))
    {
        const TResult<FAssetId> Theirs = bAsset ? FAssetPlacement::FindAssetOf(Editor.GetApplication(), Entity) : TResult<FAssetId>(FAssetId());
        const bool bSame = bAsset ? Theirs.IsOk() && *Theirs == *Asset : FEntityIcons::GetType(Entity) == FEntityIcons::GetType(Selected);
        if (bSame && Entity != Selected)
        {
            Found.Add(Entity);
        }
    }
    Found.Add(Selected);
    Editor.SelectMany(Found);
    return FCommandResult(FString::Format("Selected {}.", FString::FormatCount(Found.Num(), "entity", "entities")));
}

FString FSelectionCommands::ToggleHidden(MEditor& Editor)
{
    const TArray<MEntity> Selected = Editor.GetSelectedEntities();
    const bool bHide = Selected.ContainsByPredicate([&Editor](MEntity Entity)
    {
        return !Editor.IsHiddenInEditor(Entity);
    });
    for (const MEntity Entity : Selected)
    {
        Editor.SetHiddenInEditor(Entity, bHide);
    }
    return FString();
}

void FSelectionCommands::Isolate(MEditor& Editor)
{
    // A parent hides its children, so what is over a selected entity stays
    TSet<uint32> Selected;
    TSet<uint32> Above;
    for (const MEntity Entity : Editor.GetSelectedEntities())
    {
        Selected.Add(Entity.GetNumber());

        // What is over a parent that is known was added with it
        MEntity Parent = Entity.GetParent();
        while (Parent.IsValid() && Above.Add(Parent.GetNumber()))
        {
            Parent = Parent.GetParent();
        }
    }
    const auto IsInSelected = [&Selected](MEntity Entity)
    {
        while (Entity.IsValid() && !Selected.Contains(Entity.GetNumber()))
        {
            Entity = Entity.GetParent();
        }
        return Entity.IsValid();
    };
    TArray<MEntity> Hidden;
    for (const MEntity Entity : GetAll(Editor))
    {
        if (!Above.Contains(Entity.GetNumber()) && !IsInSelected(Entity))
        {
            Hidden.Add(Entity);
        }
    }
    Editor.HideOnly(Hidden);
}

FString FSelectionCommands::ToggleLocked(MEditor& Editor)
{
    const TArray<MEntity> Selected = Editor.GetSelectedEntities();
    const bool bLock = Selected.ContainsByPredicate([&Editor](MEntity Entity)
    {
        return !Editor.IsLockedInEditor(Entity);
    });
    for (const MEntity Entity : Selected)
    {
        Editor.SetLockedInEditor(Entity, bLock);
    }
    return FString(bLock ? FStringView("Locked: the viewport cannot pick it. The Outliner still can.") : FStringView("Unlocked."));
}

void FSelectionCommands::AddSelectMenu(TArray<FMenuItem>& Items, MEditor& Editor)
{
    Items.Add(FMenus::SubmenuBegin("Select"));
    Items.Add(FMenus::Command(Editor, "select.all", {}, "All"));
    Items.Add(FMenus::Command(Editor, "select.none", {}, "None"));
    Items.Add(FMenus::Command(Editor, "select.invert", {}, "Invert"));
    Items.Add(FMenus::Separator());
    Items.Add(Editor.CanStepSelection(false) ? FMenus::Command(Editor, "select.previous", {}, "Previous")
                                             : FMenus::Unavailable("Previous", "No earlier selection."));
    Items.Add(Editor.CanStepSelection(true) ? FMenus::Command(Editor, "select.next", {}, "Next")
                                            : FMenus::Unavailable("Next", "No later selection."));
    Items.Add(FMenus::SubmenuEnd());
}

void FSelectionCommands::AddEntityItems(TArray<FMenuItem>& Items, MEditor& Editor)
{
    const MEntity Selected = Editor.GetSelection();
    const bool bSelected = Selected.IsValid();
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "entity.group"), bSelected));
    FMenuItem Ungroup = FMenus::Command(Editor, "entity.ungroup");
    if (bSelected && Selected.GetChildren().IsEmpty())
    {
        Ungroup.bEnabled = false;
        Ungroup.Tooltip = FString::Format("{} has no children to ungroup.", Selected.GetName());
    }
    Items.Add(FMenus::ForSelection(MoveTemp(Ungroup), bSelected));
    Items.Add(FMenus::SubmenuBegin("Select Same", bSelected));
    Items.Add(FMenus::Command(Editor, "select.same", MCommandArguments().SetArgument("by", "type"), "Type"));
    Items.Add(FMenus::Command(Editor, "select.same", MCommandArguments().SetArgument("by", "asset"), "Asset"));
    Items.Add(FMenus::SubmenuEnd());
    AddVisibilityMenu(Items, Editor);
}

void FSelectionCommands::AddVisibilityMenu(TArray<FMenuItem>& Items, MEditor& Editor)
{
    const MEntity Selected = Editor.GetSelection();
    const bool bSelected = Selected.IsValid();
    Items.Add(FMenus::SubmenuBegin("Visibility"));
    FMenuItem Hide = FMenus::ForSelection(FMenus::Command(Editor, "view.hide"), bSelected);
    Hide.bChecked = bSelected && Editor.IsHiddenInEditor(Selected);
    Items.Add(MoveTemp(Hide));
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "view.isolate"), bSelected));
    Items.Add(FMenus::Command(Editor, "view.showAll"));
    FMenuItem Lock = FMenus::ForSelection(FMenus::Command(Editor, "view.lock"), bSelected);
    Lock.bChecked = bSelected && Editor.IsLockedInEditor(Selected);
    Items.Add(MoveTemp(Lock));
    Items.Add(FMenus::SubmenuEnd());
}
