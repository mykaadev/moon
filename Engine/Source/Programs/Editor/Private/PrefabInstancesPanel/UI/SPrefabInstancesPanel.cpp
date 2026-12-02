#include "PrefabInstancesPanel/UI/SPrefabInstancesPanel.h"

#include "PrefabInstancesPanel/Library/FPrefabInstances.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

static constexpr FStringView PrefabInstancesPanelId = "Scene.PrefabInstances";

SPrefabInstancesPanel::SPrefabInstancesPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SPrefabInstancesPanel::Start()
{
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(PrefabInstancesPanelId),
        .Title = "Instances",
        .Group = "Scene",
        .Icon = EUIIcon::Prefab,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SPrefabInstancesPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(PrefabInstancesPanelId);
}

void SPrefabInstancesPanel::Draw()
{
    const FPrefabInstancesView View = FPrefabInstances::GetView(Data, Editor);
    if (View.Prefab.IsEmpty())
    {
        SUI::TextInFont(View.Empty, EUIFont::Small, EUITone::Faint);
        return;
    }
    SUI::Icon(EUIIcon::Prefab, EUITone::Prefab);
    SUI::SameLine();
    SUI::TextInFont(View.Prefab, EUIFont::Strong);
    SUI::SameLine();
    SUI::Text(View.Summary, EUITone::Muted);
    if (View.Instances.IsEmpty())
    {
        SUI::TextInFont("No scene holds an instance yet. Drag the prefab from the Content Browser into the viewport to place one.", EUIFont::Small, EUITone::Faint);
        return;
    }

    // A row for each instance; an instance of the open scene opens to show its overrides
    const FUIColumn Columns[] = {{"", 20.0f}, {"Instance", 150.0f}, {"Scene", 140.0f}, {"Overrides", 110.0f}, {"Status"}};
    if (!SUI::BeginTable("PrefabInstances", Columns))
    {
        return;
    }
    for (int32 Index = 0; Index < View.Instances.Num(); ++Index)
    {
        const FPrefabInstanceView& Instance = View.Instances[Index];
        SUI::TableRow();
        SUI::TableColumn();
        if (SUI::SelectableRow(FString::Format("Instance{}", Index), Instance.bExpanded) && Instance.bInOpenScene)
        {
            FPrefabInstances::ToggleExpanded(Data, Editor, Index);
        }
        if (Instance.bInOpenScene)
        {
            SUI::Icon(Instance.bExpanded ? EUIIcon::ChevronDown : EUIIcon::ChevronRight, EUITone::Faint);
        }
        SUI::TableColumn();
        SUI::Icon(EUIIcon::Prefab, EUITone::Prefab);
        SUI::SameLine();
        SUI::Text(Instance.Name);
        SUI::TableColumn();
        SUI::TextInFont(Instance.Scene, EUIFont::MonoSmall, EUITone::Muted);
        SUI::TableColumn();
        SUI::Text(Instance.Overrides, Instance.bOverridden ? EUITone::Prefab : EUITone::Faint);
        SUI::TableColumn();
        SUI::Text(Instance.Status, EUITone::Muted);
        if (Instance.bInOpenScene)
        {
            SUI::SameLine();
            if (SUI::Button(FString::Format("Select##Instance{}", Index), EUIButton::Ghost))
            {
                FPrefabInstances::Select(Data, Editor, Index);
            }
        }
        if (!Instance.bExpanded)
        {
            continue;
        }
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
            SUI::TextInFont(Override.InstanceValue, EUIFont::MonoSmall, EUITone::Prefab);
            SUI::TableColumn();
            if (SUI::Button(FString::Format("Revert##Override{}_{}", Index, Row), EUIButton::Outline))
            {
                FPrefabInstances::Revert(Data, Editor, Index, Row);
            }
            SUI::Tooltip("Takes the prefab's value back. command: prefab.revert --path");
            SUI::SameLine();
            if (SUI::Button(FString::Format("Apply to Prefab##Override{}_{}", Index, Row), EUIButton::Outline))
            {
                FPrefabInstances::Apply(Data, Editor, Index, Row);
            }
            SUI::Tooltip("Makes this the prefab's value for every instance that did not override it. command: prefab.apply --path");
        }
    }
    SUI::EndTable();
}
