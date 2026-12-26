#include "Editor/LightsPanel/Tools/MLightsTool.h"

#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/Common/Libraries/LEntityEditsLibrary.h"
#include "Editor/LightsPanel/Libraries/LLightsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Properties/Widgets/WPropertyTableWidget.h"
#include "UI/Libraries/LUILibrary.h"

MLightsTool::MLightsTool(MEditor& InEditor)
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

void MLightsTool::Draw()
{
    const FLightsView View = LLightsLibrary::GetView(Data, Editor);
    LUILibrary::SetNextWidth(LUILibrary::Scaled(260.0f));
    (void)LUILibrary::SearchBox("Lights.Search", Data.Search, "Search lights");
    LUILibrary::SameLine();
    LUILibrary::AlignToFields();
    LUILibrary::TextInFont(View.Summary, EUIFont::Small, EUITone::Faint);
    if (View.Tables.IsEmpty())
    {
        LUILibrary::Text(Data.Search.IsEmpty() ? "No lights in this scene." : "No light matches.", EUITone::Faint);
    }
    for (const FLightsTableView& Table : View.Tables)
    {
        LUILibrary::SectionLabel(Table.Title);
        FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
        Context.World = &Editor.GetShownWorld();
        Context.HiddenProperties = {Table.HiddenProperty};
        const FPropertyTableEvent Event = WPropertyTableWidget::Draw(
            Table.Id, Table.Rows, Context, LUILibrary::GetTableHeight(Table.Rows.Num()), [this, &Table](int32 Row, const FPropertyEdit& Edit)
        {
            LLightsLibrary::RecordEdit(Data, Editor, Table, Row, Edit);
        });
        LLightsLibrary::Run(Editor, Table, Event);
    }
    LEntityEditsLibrary::EndFrame(Data.Edit, Editor, LUILibrary::IsFieldChanging());
}
