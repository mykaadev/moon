#include "DetailsPanel.h"

#include "Application/Application.h"
#include "AssetRegistry.h"
#include "Assets/AssetManager.h"
#include "Editor.h"
#include "PropertyGrid.h"
#include "UI/UI.h"
#include "UI/UIContext.h"
#include "World/ComponentRegistry.h"
#include "World/Components.h"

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
    if (!Entity.IsValid())
    {
        SUI::TextWrapped("Select an entity in the Outliner or the viewport.", EUITone::Faint);
        return;
    }

    // The name, and which entity of which world this is
    FString Name(Entity.GetName());
    if (SUI::TextField("Name", Name, "Name"))
    {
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
        bChanged = SPropertyGrid::Draw(Type.Struct->Name, *Type.Struct, Component, Assets) || bChanged;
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
            Type.Add(Entity);
        }
    }
    SUI::EndPopupMenu();
}
