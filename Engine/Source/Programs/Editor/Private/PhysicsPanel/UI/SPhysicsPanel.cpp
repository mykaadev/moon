#include "PhysicsPanel/UI/SPhysicsPanel.h"

#include "Common/Library/FDebugToggles.h"
#include "Common/Library/FEntityIcons.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "PhysicsPanel/Library/FPhysicsPanel.h"
#include "UI/Widgets/SUI.h"

SPhysicsPanel::SPhysicsPanel(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc Panel(FEditorPanels::Physics, "Physics");
    Panel.Group = FUIPanelGroups::Debug;
    Panel.Icon = EUIIcon::Move;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.DefaultSize = FVector2(820.0f, 360.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void SPhysicsPanel::Draw()
{
    const FPhysicsPanelView View = FPhysicsPanel::GetView(Data, Editor);
    DrawToggles();
    SUI::SetNextWidth(SUI::Scaled(260.0f));
    (void)SUI::SearchBox("Physics.Search", Data.Search, "Search bodies");
    SUI::SameLine();
    SUI::Checkbox("Awake only", Data.bAwakeOnly);
    SUI::Tooltip("Lists only the bodies that move now; a body at rest sleeps");
    SUI::SameLine();
    SUI::AlignToFields();
    SUI::TextInFont(View.Summary, EUIFont::Small, EUITone::Faint);
    if (!SUI::BeginTabs("Physics.Tabs"))
    {
        return;
    }
    if (SUI::BeginTab("Bodies"))
    {
        DrawBodies(View);
        SUI::EndTab();
    }
    if (SUI::BeginTab("Contacts"))
    {
        DrawContacts(View);
        SUI::EndTab();
    }
    SUI::EndTabs();
}

void SPhysicsPanel::DrawToggles()
{
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    if (Debug == nullptr)
    {
        return;
    }
    SUI::AlignToFields();
    SUI::Text("Draw", EUITone::Faint);
    for (const FDebugCategory& Category : Debug->GetCategories())
    {
        if (Category.Group != FPhysicsPanel::DebugGroup)
        {
            continue;
        }
        const FStringView Name = Category.Name.GetText();
        SUI::SameLine();
        if (SUI::ToggleChip(Name, Category.Label, Category.Color, Debug->IsShown(Name)))
        {
            FDebugToggles::Toggle(Editor, Name);
        }
        SUI::Tooltip(FString::Format("Draws them over the scene: show {}", Name));
    }
}

void SPhysicsPanel::DrawBodies(const FPhysicsPanelView& View)
{
    if (View.Bodies.IsEmpty())
    {
        SUI::Text(Data.Search.IsEmpty() && !Data.bAwakeOnly ? "No bodies in this scene." : "No body matches.", EUITone::Faint);
        return;
    }
    const FUIColumn Columns[] = {
        FUIColumn::Stretched("Entity"),
        FUIColumn::Fixed("Type", 84.0f),
        FUIColumn::Fixed("Shape", 120.0f),
        FUIColumn::Fixed("Layer", 100.0f),
        FUIColumn::Fixed("State", 70.0f),
        FUIColumn::Fixed("Speed cm/s", 90.0f),
    };
    if (!SUI::BeginTable("Physics.Bodies", Columns, SUI::GetAvailableSize().Y))
    {
        return;
    }
    for (int32 Index = 0; Index < View.Bodies.Num(); ++Index)
    {
        const FDebugBody& Body = View.Bodies[Index];
        SUI::TableRow();
        SUI::TableColumn();
        if (!SUI::IsRowVisible())
        {
            continue;
        }
        const FPhysicsBodyView Row = FPhysicsPanel::Describe(Body);
        DrawRow(FString::Format("Physics.Body{}", Index), Body.Entity);
        SUI::TableColumn();
        SUI::Text(Row.Type, EUITone::Muted);
        SUI::TableColumn();
        SUI::Text(Row.Shape, EUITone::Muted);
        SUI::TableColumn();
        SUI::Text(Row.Layer, EUITone::Muted);
        SUI::TableColumn();
        SUI::Text(Row.State, Body.bAwake ? EUITone::Ok : EUITone::Faint);
        SUI::TableColumn();
        SUI::TextInFont(Row.Speed, EUIFont::MonoSmall, Body.bAwake ? EUITone::Normal : EUITone::Faint);
    }
    SUI::EndTable();
}

void SPhysicsPanel::DrawContacts(const FPhysicsPanelView& View)
{
    if (View.Contacts.IsEmpty())
    {
        SUI::Text(Data.Search.IsEmpty() ? "Nothing touches now." : "No contact matches.", EUITone::Faint);
        return;
    }
    const FUIColumn Columns[] = {
        FUIColumn::Stretched("Entity"),
        FUIColumn::Stretched("Touches"),
        FUIColumn::Fixed("Type", 84.0f),
    };
    if (!SUI::BeginTable("Physics.Contacts", Columns, SUI::GetAvailableSize().Y))
    {
        return;
    }
    for (int32 Index = 0; Index < View.Contacts.Num(); ++Index)
    {
        const FDebugContact& Contact = View.Contacts[Index];
        SUI::TableRow();
        SUI::TableColumn();
        if (!SUI::IsRowVisible())
        {
            continue;
        }
        DrawRow(FString::Format("Physics.Contact{}", Index), Contact.A);
        SUI::TableColumn();
        DrawName(Contact.B);
        SUI::TableColumn();
        SUI::Text(Contact.bSensor ? "Inside" : "Touch", EUITone::Muted);
    }
    SUI::EndTable();
}

void SPhysicsPanel::DrawName(MEntity Entity)
{
    SUI::Icon(FEntityIcons::GetIcon(Entity), FEntityIcons::GetColor(Entity));
    SUI::SameLine();
    SUI::TextClipped(Entity.GetName(), SUI::GetAvailableSize().X);
}

void SPhysicsPanel::DrawRow(FStringView Id, MEntity Entity)
{
    if (SUI::SelectableRow(Id, Editor.IsSelected(Entity)))
    {
        Editor.Select(Entity);
    }
    if (SUI::WasDoubleClicked())
    {
        (void)Editor.RunCommand("view.focus");
    }
    SUI::Tooltip(FString::Format("{}\nClick to select. Double-click to look at it in the viewport.", Entity.GetName()));
    DrawName(Entity);
}
