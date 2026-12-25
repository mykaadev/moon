#include "LightsPanel/UI/SLightsPanel.h"

#include "Common/Library/FEditorFields.h"
#include "Common/Library/FEntityEdits.h"
#include "LightsPanel/Library/FLights.h"
#include "MEditor.h"
#include "Properties/UI/SPropertyTable.h"
#include "UI/Widgets/SUI.h"

SLightsPanel::SLightsPanel(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc Panel(FEditorPanels::Lights, "Lights");
    Panel.Group = FUIPanelGroups::Scene;
    Panel.Icon = EUIIcon::Star;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.DefaultSize = FVector2(820.0f, 360.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void SLightsPanel::Draw()
{
    const FLightsView View = FLights::GetView(Data, Editor);
    SUI::SetNextWidth(SUI::Scaled(260.0f));
    (void)SUI::SearchBox("Lights.Search", Data.Search, "Search lights");
    SUI::SameLine();
    SUI::AlignToFields();
    SUI::TextInFont(View.Summary, EUIFont::Small, EUITone::Faint);
    if (View.Tables.IsEmpty())
    {
        SUI::Text(Data.Search.IsEmpty() ? "No lights in this scene." : "No light matches.", EUITone::Faint);
    }
    for (const FLightsTableView& Table : View.Tables)
    {
        SUI::SectionLabel(Table.Title);
        FPropertyGridContext Context = FEditorFields::MakeContext(Editor);
        Context.World = &Editor.GetShownWorld();
        Context.HiddenProperties = {Table.HiddenProperty};
        const FPropertyTableEvent Event = SPropertyTable::Draw(
            Table.Id, Table.Rows, Context, SUI::GetTableHeight(Table.Rows.Num()), [this, &Table](int32 Row, const FPropertyEdit& Edit)
        {
            FLights::RecordEdit(Data, Editor, Table, Row, Edit);
        });
        FLights::Run(Editor, Table, Event);
    }
    FEntityEdits::EndFrame(Data.Edit, Editor, SUI::IsFieldChanging());
}
