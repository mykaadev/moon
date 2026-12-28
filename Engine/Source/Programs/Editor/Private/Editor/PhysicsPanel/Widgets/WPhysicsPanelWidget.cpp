#include "Editor/PhysicsPanel/Widgets/WPhysicsPanelWidget.h"

#include "Editor/Common/Libraries/LDebugTogglesLibrary.h"
#include "Editor/Common/Libraries/LEntityIconsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/PhysicsPanel/Libraries/LPhysicsPanelLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

WPhysicsPanelWidget::WPhysicsPanelWidget(MEditor& InEditor)
    : Editor(InEditor)
{
}

void WPhysicsPanelWidget::Draw()
{
    const FPhysicsPanelView View = LPhysicsPanelLibrary::GetView(Data, Editor);
    DrawToggles();
    LUILibrary::SetNextWidth(LUILibrary::Scaled(260.0f));
    (void)LUILibrary::SearchBox("Physics.Search", Data.Search, "Search bodies");
    LUILibrary::SameLine();
    LUILibrary::Checkbox("Awake only", Data.bAwakeOnly);
    LUILibrary::Tooltip("Lists only the bodies that move now; a body at rest sleeps");
    LUILibrary::SameLine();
    LUILibrary::AlignToFields();
    LUILibrary::TextInFont(View.Summary, EUIFont::Small, EUITone::Faint);
    if (!LUILibrary::BeginTabs("Physics.Tabs"))
    {
        return;
    }
    if (LUILibrary::BeginTab("Bodies"))
    {
        DrawBodies(View);
        LUILibrary::EndTab();
    }
    if (LUILibrary::BeginTab("Contacts"))
    {
        DrawContacts(View);
        LUILibrary::EndTab();
    }
    LUILibrary::EndTabs();
}

void WPhysicsPanelWidget::DrawToggles()
{
    const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    if (Debug == nullptr)
    {
        return;
    }
    LUILibrary::AlignToFields();
    LUILibrary::Text("Draw", EUITone::Faint);
    for (const FDebugCategory& Category : Debug->GetCategories())
    {
        if (Category.Group != LPhysicsPanelLibrary::DebugGroup)
        {
            continue;
        }
        const FStringView Name = Category.Name.GetText();
        LUILibrary::SameLine();
        if (LUILibrary::ToggleChip(Name, Category.Label, Category.Color, Debug->IsShown(Name)))
        {
            LDebugTogglesLibrary::Toggle(Editor, Name);
        }
        LUILibrary::Tooltip(FString::Format("Draws them over the scene: show {}", Name));
    }
}

void WPhysicsPanelWidget::DrawBodies(const FPhysicsPanelView& View)
{
    if (View.Bodies.IsEmpty())
    {
        LUILibrary::Text(Data.Search.IsEmpty() && !Data.bAwakeOnly ? "No bodies in this scene." : "No body matches.", EUITone::Faint);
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
    if (!LUILibrary::BeginTable("Physics.Bodies", Columns, LUILibrary::GetAvailableSize().Y))
    {
        return;
    }
    for (int32 Index = 0; Index < View.Bodies.Num(); ++Index)
    {
        const FDebugBody& Body = View.Bodies[Index];
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        if (!LUILibrary::IsRowVisible())
        {
            continue;
        }
        const FPhysicsBodyView Row = LPhysicsPanelLibrary::Describe(Body);
        DrawRow(FString::Format("Physics.Body{}", Index), Body.Entity);
        LUILibrary::TableColumn();
        LUILibrary::Text(Row.Type, EUITone::Muted);
        LUILibrary::TableColumn();
        LUILibrary::Text(Row.Shape, EUITone::Muted);
        LUILibrary::TableColumn();
        LUILibrary::Text(Row.Layer, EUITone::Muted);
        LUILibrary::TableColumn();
        LUILibrary::Text(Row.State, Body.bAwake ? EUITone::Ok : EUITone::Faint);
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(Row.Speed, EUIFont::MonoSmall, Body.bAwake ? EUITone::Normal : EUITone::Faint);
    }
    LUILibrary::EndTable();
}

void WPhysicsPanelWidget::DrawContacts(const FPhysicsPanelView& View)
{
    if (View.Contacts.IsEmpty())
    {
        LUILibrary::Text(Data.Search.IsEmpty() ? "Nothing touches now." : "No contact matches.", EUITone::Faint);
        return;
    }
    const FUIColumn Columns[] = {
        FUIColumn::Stretched("Entity"),
        FUIColumn::Stretched("Touches"),
        FUIColumn::Fixed("Type", 84.0f),
    };
    if (!LUILibrary::BeginTable("Physics.Contacts", Columns, LUILibrary::GetAvailableSize().Y))
    {
        return;
    }
    for (int32 Index = 0; Index < View.Contacts.Num(); ++Index)
    {
        const FDebugContact& Contact = View.Contacts[Index];
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        if (!LUILibrary::IsRowVisible())
        {
            continue;
        }
        DrawRow(FString::Format("Physics.Contact{}", Index), Contact.A);
        LUILibrary::TableColumn();
        DrawName(Contact.B);
        LUILibrary::TableColumn();
        LUILibrary::Text(Contact.bSensor ? "Inside" : "Touch", EUITone::Muted);
    }
    LUILibrary::EndTable();
}

void WPhysicsPanelWidget::DrawName(FEntity Entity)
{
    LUILibrary::Icon(LEntityIconsLibrary::GetIcon(Editor, Entity), LEntityIconsLibrary::GetColor(Editor, Entity));
    LUILibrary::SameLine();
    LUILibrary::TextClipped(Entity.GetName(), LUILibrary::GetAvailableSize().X);
}

void WPhysicsPanelWidget::DrawRow(FStringView Id, FEntity Entity)
{
    if (LUILibrary::SelectableRow(Id, Editor.IsSelected(Entity)))
    {
        Editor.Select(Entity);
    }
    if (LUILibrary::WasDoubleClicked())
    {
        (void)Editor.RunCommand("view.focus");
    }
    LUILibrary::Tooltip(FString::Format("{}\nClick to select. Double-click to look at it in the viewport.", Entity.GetName()));
    DrawName(Entity);
}
