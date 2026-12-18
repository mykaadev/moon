#include "PrefabInstancesPanel/UI/SPrefabInstancesPanel.h"

#include "PrefabInstancesPanel/Library/FPrefabInstances.h"

#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "Panels/FEditorPanels.h"
#include "UI/Widgets/SUI.h"

SPrefabInstancesPanel::SPrefabInstancesPanel(MEditor& InEditor)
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

void SPrefabInstancesPanel::Draw()
{
    const FPrefabInstancesView View = FPrefabInstances::GetView(Data, Editor);
    if (View.Prefab.IsEmpty())
    {
        SUI::TextInFont(View.Empty, EUIFont::Small, EUITone::Faint);
        return;
    }
    SUI::Icon(EUIIcon::Layers, EUITone::Code);
    SUI::SameLine();
    SUI::TextInFont(View.Prefab, EUIFont::Strong);
    SUI::SameLine();
    SUI::Text(View.Summary, EUITone::Muted);
    if (View.Instances.IsEmpty())
    {
        SUI::TextInFont(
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
    if (!SUI::BeginTable("PrefabInstances", Columns))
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
    SUI::EndTable();
}

void SPrefabInstancesPanel::DrawInstance(const FPrefabInstanceView& Instance, int32 Index)
{
    SUI::TableRow();
    SUI::TableColumn();
    const bool bClicked = SUI::SelectableRow(FString::Format("Instance{}", Index), Instance.bExpanded);
    SUI::Tooltip(FString::Format("{}\n{}", Instance.Name,
        Instance.bInOpenScene ? "Click to show or hide the values this instance changes." : "Open its scene to see the values it changes."));
    if (bClicked && Instance.bInOpenScene)
    {
        FPrefabInstances::ToggleExpanded(Data, Editor, Index);
    }
    if (Instance.bInOpenScene)
    {
        SUI::Icon(Instance.bExpanded ? EUIIcon::ChevronDown : EUIIcon::ChevronRight, EUITone::Faint);
    }
    SUI::TableColumn();
    SUI::Icon(EUIIcon::Layers, EUITone::Code);
    SUI::SameLine();
    SUI::Text(Instance.Name);
    SUI::TableColumn();
    SUI::TextInFont(Instance.Scene, EUIFont::MonoSmall, EUITone::Muted);
    SUI::TableColumn();
    SUI::Text(Instance.Overrides, Instance.bOverridden ? EUITone::Code : EUITone::Faint);
    SUI::TableColumn();
    SUI::Text(Instance.Status, EUITone::Muted);
    if (Instance.bInOpenScene)
    {
        SUI::SameLine();
        if (SUI::Button(FString::Format("Select Instance##Instance{}", Index), EUIButton::Ghost))
        {
            FPrefabInstances::Select(Data, Editor, Index);
        }
        SUI::Tooltip("Select Instance\nSelects this instance in the open scene.");
    }
}

void SPrefabInstancesPanel::DrawOverrides(const FPrefabInstanceView& Instance, int32 Index)
{
    if (Instance.Rows.IsEmpty())
    {
        SUI::TableRow();
        for (int32 Column = 0; Column < 5; ++Column)
        {
            SUI::TableColumn();
        }
        SUI::TextInFont("No overrides: this instance follows the prefab exactly.", EUIFont::Small, EUITone::Faint);
    }

    // Each override: where, the prefab's value → the instance's, and what to do with it
    for (int32 Row = 0; Row < Instance.Rows.Num(); ++Row)
    {
        const FPrefabOverrideView& Override = Instance.Rows[Row];
        SUI::TableRow();
        SUI::TableColumn();
        SUI::TableColumn();
        SUI::TextInFont(Override.Label, EUIFont::MonoSmall);
        SUI::TableColumn();
        SUI::TextInFont(Override.PrefabValue, EUIFont::MonoSmall, EUITone::Faint);
        SUI::SameLine();
        SUI::Text("\xE2\x86\x92", EUITone::Dim);
        SUI::TableColumn();
        SUI::TextInFont(Override.InstanceValue, EUIFont::MonoSmall, EUITone::Code);
        SUI::TableColumn();
        if (SUI::Button(FString::Format("Revert to Prefab##Override{}_{}", Index, Row), EUIButton::Outline))
        {
            FPrefabInstances::Revert(Data, Editor, Index, Row);
        }
        SUI::Tooltip("Revert to Prefab\nTakes the prefab's value back.");
        SUI::SameLine();
        if (SUI::Button(FString::Format("Apply to Prefab##Override{}_{}", Index, Row), EUIButton::Outline))
        {
            FPrefabInstances::Apply(Data, Editor, Index, Row);
        }
        SUI::Tooltip("Apply to Prefab\nEvery instance that kept this value changes too.");
    }
}
