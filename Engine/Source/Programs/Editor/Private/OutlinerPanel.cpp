#include "OutlinerPanel.h"

#include "Application/Application.h"
#include "Editor.h"
#include "LevelDocument.h"
#include "UI/UI.h"
#include "UI/UIContext.h"
#include "World/Components.h"

// The id of the Outliner panel
static constexpr FStringView OutlinerPanelId = "Level.Outliner";

SOutlinerPanel::SOutlinerPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SOutlinerPanel::Start()
{
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(OutlinerPanelId),
        .Title = "Outliner",
        .Group = "Level",
        .Icon = EUIIcon::Entity,
        .DefaultDock = EUIDock::RightTop,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SOutlinerPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(OutlinerPanelId);
}

void SOutlinerPanel::Draw()
{
    // The search, then the button that adds an entity
    const float AddWidth = SUI::GetFieldHeight() + SUI::GetItemSpacing().X;
    SUI::SetNextWidth(SUI::GetAvailableSize().X - AddWidth);
    (void)SUI::SearchBox("Search", Search, "Search entities");
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Plus, "Add an empty entity in the middle of the view", EUIButton::Secondary))
    {
        Editor.AddEntity(Editor.GetViewCenter());
    }

    // Every entity, in the order they were made
    MWorld& World = Editor.GetShownWorld();
    TArray<FRow> Rows;
    World.Each<FNameComponent>([&Rows](FEntity Entity, FNameComponent&)
        { Rows.Add({Entity, Entity.GetParent()}); });
    Rows.Sort([](const FRow& Left, const FRow& Right)
        { return Left.Entity.GetNumber() < Right.Entity.GetNumber(); });
    SUI::TextInFont(FString::Format("{} \xC2\xB7 {} entities \xC2\xB7 {}", Editor.GetLevel().GetName(), Rows.Num(), Editor.IsPlaying() ? "play world" : "edit world"), EUIFont::Small, EUITone::Faint);

    static constexpr FUIColumn Columns[] = {{"Name", 0.0f, 1.0f}};
    if (!SUI::BeginTable("Entities", Columns, 0.0f, false))
    {
        return;
    }

    // With a search, the matching entities in one flat list; without, roots with their children below
    int32 Index = 0;
    for (const FRow& Row : Rows)
    {
        if (!Search.IsEmpty())
        {
            if (FStringView(Row.Entity.GetName()).Contains(Search, ECaseSensitivity::Insensitive))
            {
                DrawRow({Row.Entity, FEntity()}, {}, 0, Index);
            }
        }
        else if (!Row.Parent.IsValid())
        {
            DrawRow(Row, Rows, 0, Index);
        }
    }
    SUI::EndTable();
    if (Rows.IsEmpty())
    {
        SUI::TextWrapped(Editor.IsPlaying() ? "The game's world is empty." : "The edit world is empty. Add an entity with +, or press Play to run the game.", EUITone::Faint);
    }
}

void SOutlinerPanel::DrawRow(const FRow& Row, const TArray<FRow>& Rows, int32 Depth, int32& Index)
{
    SUI::TableRow();
    SUI::TableColumn();
    const FString Id = FString::Format("Entity.{}", Row.Entity.GetNumber());
    if (SUI::SelectableRow(Id, Row.Entity == Editor.GetSelection()))
    {
        Editor.Select(Row.Entity);
    }
    SUI::Indent(static_cast<float>(Depth) * 14.0f);
    SUI::Icon(EUIIcon::Entity, EUITone::Faint);
    SUI::SameLine(6.0f);
    SUI::Text(Row.Entity.GetName());
    SUI::Unindent(static_cast<float>(Depth) * 14.0f);
    ++Index;

    for (const FRow& Child : Rows)
    {
        if (Child.Parent == Row.Entity)
        {
            DrawRow(Child, Rows, Depth + 1, Index);
        }
    }
}
