#include "DetailsPanel.h"

#include "Application/Application.h"
#include "AssetRegistry.h"
#include "Assets/AssetManager.h"
#include "Editor.h"
#include "PropertyGrid.h"
#include "Reflection/PropertyText.h"
#include "UI/UI.h"
#include "UI/UIContext.h"
#include "World/ComponentRegistry.h"
#include "World/Components.h"
#include "WorldCommands.h"

// The id of the Details panel
static constexpr FStringView DetailsPanelId = "Level.Details";

SDetailsPanel::SDetailsPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SDetailsPanel::Start()
{
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(DetailsPanelId),
        .Title = "Details",
        .Group = "Level",
        .Icon = EUIIcon::Settings,
        .DefaultDock = EUIDock::RightBottom,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SDetailsPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(DetailsPanelId);
}

void SDetailsPanel::Draw()
{
    const FEntity Entity = Editor.GetSelection();
    if (Edit.IsSet() && Edit->Entity != Entity)
    {
        EndEdit();
    }
    if (!Entity.IsValid())
    {
        SUI::TextWrapped("Select an entity in the Outliner or the viewport.", EUITone::Faint);
        return;
    }

    // The name, and which entity of which world this is
    FString Name(Entity.GetName());
    if (SUI::TextField("Name", Name, "Name"))
    {
        BeginEdit(Entity, "Rename Entity");
        if (Edit.IsSet())
        {
            Edit->bRenamed = true;
        }
        Entity.Get<FNameComponent>().Name = Name;
    }
    const FStringView WorldName = Editor.IsPlaying() ? "play world" : "edit world";
    const FEntity Parent = Entity.GetParent();
    SUI::TextInFont(Parent.IsValid() ? FString::Format("Child of {} \xC2\xB7 {}", Parent.GetName(), WorldName) : FString(WorldName), EUIFont::Small, EUITone::Faint);

    // Each reflected component of the entity, with its properties
    MApplication& Application = Editor.GetApplication();
    const MComponentRegistry& Types = Application.GetComponentTypes();
    const MAssetRegistry* const Assets = &Application.GetAssets().GetRegistry();
    TArray<FString> Shown;
    bool bChanged = false;
    for (const FComponentType& Type : Types.GetTypes())
    {
        void* const Component = Type.Find(Entity);
        if (Component == nullptr || Type.Struct->Name == "FNameComponent")
        {
            Shown.Add(Type.Struct->Name);
            continue;
        }
        Shown.Add(Type.Struct->Name);
        SUI::SectionLabel(Type.Struct->DisplayName);
        SUI::SameLine();
        SUI::AlignRight(SUI::GetFieldHeight());
        if (SUI::IconButton(EUIIcon::Close, FString::Format("Remove {}", Type.Struct->DisplayName)))
        {
            AddOrRemove(Entity, Type, false);
            continue;
        }

        // Each change goes into a transaction before it is written; the property's path names it
        const FString ComponentName = Type.Struct->DisplayName;
        const FPropertyEditFunction OnBeforeEdit = [this, Entity, &ComponentName](const FPropertyEdit& Change)
        {
            BeginEdit(Entity, Change.bReset ? FString::Format("Reset {}.{}", ComponentName, Change.Path) : FString::Format("Edit {}", ComponentName));
            if (Edit.IsSet())
            {
                Edit->Changes.Add({.Path = FString::Format("{}.{}", ComponentName, Change.Path), .bReset = Change.bReset});
            }
        };
        bChanged = SPropertyGrid::Draw(Type.Struct->Name, *Type.Struct, Component, {.Assets = Assets, .World = &Editor.GetShownWorld()}, OnBeforeEdit) || bChanged;
    }

    // A moved entity jumps to its new place instead of sliding there
    if (bChanged)
    {
        if (FTransformComponent* const Transform = Entity.Find<FTransformComponent>())
        {
            Transform->bTeleport = true;
        }
    }

    // Components that reflection does not describe, by name
    TArray<FString> Others;
    for (const FString& Component : Editor.GetShownWorld().GetComponentNames(Entity))
    {
        if (!Shown.Contains(Component))
        {
            Others.Add(Component);
        }
    }
    if (!Others.IsEmpty())
    {
        SUI::SectionLabel("Other components");
        for (const FString& Component : Others)
        {
            SUI::TextMono(Component, EUITone::Muted);
        }
        SUI::Tooltip("Mark a component's members with MPROPERTY and register it to show its values here.");
    }

    SUI::Space(6.0f);
    DrawAddComponent(Entity);
    SUI::SameLine();
    if (SUI::Button("Delete Entity", EUIButton::Danger, EUIIcon::Delete))
    {
        Editor.DestroySelection();
    }
    SUI::Tooltip("Destroys the entity and its children");

    // An edit ends when no field is held any more
    if (Edit.IsSet() && !SUI::IsAnyItemActive())
    {
        EndEdit();
    }
}

void SDetailsPanel::BeginEdit(FEntity Entity, FStringView Title)
{
    // The play world keeps no history
    if (Edit.IsSet() || Editor.IsPlaying())
    {
        return;
    }
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(Title, EChangeSource::Editor);
    Transactions.Modify(Entity);
    Edit = FDetailsEdit{.Entity = Entity, .Reference = FWorldCommands::GetReference(Entity)};
}

void SDetailsPanel::EndEdit()
{
    // The commands that make the same change, with the values it ended with
    MTransactions& Transactions = Editor.GetTransactions();
    const FDetailsEdit Ended = MoveTemp(Edit.GetValue());
    Edit.Reset();
    if (!Transactions.IsOpen())
    {
        return;
    }
    if (Ended.Entity.IsValid())
    {
        if (Ended.bRenamed)
        {
            Transactions.AddCommand(FString::Format("entity.rename --entity={} --name={}", Ended.Reference, Ended.Entity.GetName()));
        }
        TArray<FString> Lines;
        for (const FDetailsChange& Change : Ended.Changes)
        {
            const TResult<FPropertyTarget> Target = FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Ended.Entity, Change.Path);
            if (Target.IsError() || Target->Property->Kind == EPropertyKind::Struct)
            {
                continue;
            }
            const FString Line = Change.bReset ? FString::Format("property.reset --entity={} --path={}", Ended.Reference, Change.Path)
                                               : FString::Format("property.set --entity={} --path={} --value={}", Ended.Reference, Change.Path,
                                                     FPropertyText::WriteValue(*Target->Property, Target->Property->GetAddress(Target->Object)));
            Lines.AddUnique(Line);
        }
        for (const FString& Line : Lines)
        {
            Transactions.AddCommand(Line);
        }
    }
    Transactions.End();
}

void SDetailsPanel::AddOrRemove(FEntity Entity, const FComponentType& Type, bool bAdd)
{
    // The play world changes at once; the edit world through the command, which can be undone
    if (Editor.IsPlaying())
    {
        if (bAdd)
        {
            Type.Add(Entity);
        }
        else
        {
            Type.Remove(Entity);
        }
        return;
    }
    Editor.RunCommand(bAdd ? "component.add" : "component.remove", FCommandArguments().Set("entity", FWorldCommands::GetReference(Entity)).Set("component", Type.Struct->DisplayName));
}

void SDetailsPanel::DrawAddComponent(FEntity Entity)
{
    // A menu of the registered components that the entity does not have yet
    static constexpr FStringView MenuId = "AddComponent";
    if (SUI::Button("Add Component", EUIButton::Secondary, EUIIcon::Plus))
    {
        SUI::OpenPopupMenu(MenuId);
    }
    if (!SUI::BeginPopupMenu(MenuId))
    {
        return;
    }
    for (const FComponentType& Type : Editor.GetApplication().GetComponentTypes().GetTypes())
    {
        if (Type.Find(Entity) == nullptr && SUI::MenuItem(Type.Struct->DisplayName))
        {
            AddOrRemove(Entity, Type, true);
        }
    }
    SUI::EndPopupMenu();
}
