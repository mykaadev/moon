#include "Editor/PrefabInstancesPanel/Tools/MPrefabInstancesTool.h"

#include "Editor/PrefabInstancesPanel/Libraries/LPrefabInstancesLibrary.h"

#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Libraries/LUILibrary.h"

MPrefabInstancesTool::MPrefabInstancesTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc InstancesPanel(FEditorPanels::PrefabInstances, "Prefab Instances");
    InstancesPanel.Group = FUIPanelGroups::Scene;
    InstancesPanel.bMainSection = true;
    InstancesPanel.bListed = false;
    InstancesPanel.Icon = EUIIcon::Layers;
    InstancesPanel.DefaultDock = EUIDock::Bottom;
    InstancesPanel.bOpenByDefault = false;
    InstancesPanel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(InstancesPanel));
}

void MPrefabInstancesTool::Draw()
{
    const FPrefabInstancesView View = LPrefabInstancesLibrary::GetView(Data, Editor);
    if (View.Prefab.IsEmpty())
    {
        LUILibrary::TextInFont(View.Empty, EUIFont::Small, EUITone::Faint);
        return;
    }
    LUILibrary::Icon(EUIIcon::Layers, EUITone::Code);
    LUILibrary::SameLine();
    LUILibrary::TextInFont(View.Prefab, EUIFont::Strong);
    LUILibrary::SameLine();
    LUILibrary::Text(View.Summary, EUITone::Muted);
    if (View.Instances.IsEmpty())
    {
        LUILibrary::TextInFont(
            "No scene holds an instance yet. Drag the prefab from the Content Browser into the viewport to place one.",
            EUIFont::Small, EUITone::Faint);
        return;
    }

    // A row for each instance; an instance of the open scene opens to show its overrides
    const FUIColumn Columns[] = {
        FUIColumn::Fixed("", 20.0f),
        FUIColumn::Fixed("Instance", 150.0f),
        FUIColumn::Fixed("Scene", 140.0f),
        FUIColumn::Fixed("Overrides", 110.0f),
        FUIColumn::Stretched("Status"),
    };
    if (!LUILibrary::BeginTable("PrefabInstances", Columns))
    {
        return;
    }
    for (int32 Index = 0; Index < View.Instances.Num(); ++Index)
    {
        DrawInstance(View.Instances[Index], Index);
        if (View.Instances[Index].bExpanded)
        {
            DrawOverrides(View.Instances[Index], Index);
        }
    }
    LUILibrary::EndTable();
}

void MPrefabInstancesTool::DrawInstance(const FPrefabInstanceView& Instance, int32 Index)
{
    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    const bool bClicked = LUILibrary::SelectableRow(FString::Format("Instance{}", Index), Instance.bExpanded);
    LUILibrary::Tooltip(FString::Format("{}\n{}", Instance.Name,
        Instance.bInOpenScene ? "Click to show or hide the values this instance changes." : "Open its scene to see the values it changes."));
    if (bClicked && Instance.bInOpenScene)
    {
        LPrefabInstancesLibrary::ToggleExpanded(Data, Editor, Index);
    }
    if (Instance.bInOpenScene)
    {
        LUILibrary::Icon(Instance.bExpanded ? EUIIcon::ChevronDown : EUIIcon::ChevronRight, EUITone::Faint);
    }
    LUILibrary::TableColumn();
    LUILibrary::Icon(EUIIcon::Layers, EUITone::Code);
    LUILibrary::SameLine();
    LUILibrary::Text(Instance.Name);
    LUILibrary::TableColumn();
    LUILibrary::TextInFont(Instance.Scene, EUIFont::MonoSmall, EUITone::Muted);
    LUILibrary::TableColumn();
    LUILibrary::Text(Instance.Overrides, Instance.bOverridden ? EUITone::Code : EUITone::Faint);
    LUILibrary::TableColumn();
    LUILibrary::Text(Instance.Status, EUITone::Muted);
    if (Instance.bInOpenScene)
    {
        LUILibrary::SameLine();
        if (LUILibrary::Button(FString::Format("Select Instance##Instance{}", Index), EUIButton::Ghost))
        {
            LPrefabInstancesLibrary::Select(Data, Editor, Index);
        }
        LUILibrary::Tooltip("Select Instance\nSelects this instance in the open scene.");
    }
}

void MPrefabInstancesTool::DrawOverrides(const FPrefabInstanceView& Instance, int32 Index)
{
    if (Instance.Rows.IsEmpty())
    {
        LUILibrary::TableRow();
        for (int32 Column = 0; Column < 5; ++Column)
        {
            LUILibrary::TableColumn();
        }
        LUILibrary::TextInFont("No overrides: this instance follows the prefab exactly.", EUIFont::Small, EUITone::Faint);
    }

    // Each override: where, the prefab's value → the instance's, and what to do with it
    for (int32 Row = 0; Row < Instance.Rows.Num(); ++Row)
    {
        const FPrefabOverrideView& Override = Instance.Rows[Row];
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(Override.Label, EUIFont::MonoSmall);
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(Override.PrefabValue, EUIFont::MonoSmall, EUITone::Faint);
        LUILibrary::SameLine();
        LUILibrary::Text("\xE2\x86\x92", EUITone::Dim);
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(Override.InstanceValue, EUIFont::MonoSmall, EUITone::Code);
        LUILibrary::TableColumn();
        if (LUILibrary::Button(FString::Format("Revert to Prefab##Override{}_{}", Index, Row), EUIButton::Outline))
        {
            LPrefabInstancesLibrary::Revert(Data, Editor, Index, Row);
        }
        LUILibrary::Tooltip("Revert to Prefab\nTakes the prefab's value back.");
        LUILibrary::SameLine();
        if (LUILibrary::Button(FString::Format("Apply to Prefab##Override{}_{}", Index, Row), EUIButton::Outline))
        {
            LPrefabInstancesLibrary::Apply(Data, Editor, Index, Row);
        }
        LUILibrary::Tooltip("Apply to Prefab\nEvery instance that kept this value changes too.");
    }
}
