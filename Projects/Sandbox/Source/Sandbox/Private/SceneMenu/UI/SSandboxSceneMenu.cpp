#include "SceneMenu/UI/SSandboxSceneMenu.h"

#include "UI/Data/FUIStyle.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUIPainter.h"

SSandboxSceneMenu::SSandboxSceneMenu(const MUIContext& InUI)
    : UI(InUI)
{
}

void SSandboxSceneMenu::Draw(SUIPainter& Painter, TArrayView<const FSandboxScene> Scenes, int32 Current)
{
    if (bOpen && !Scenes.IsEmpty())
    {
        DrawList(Painter, Scenes, Current);
    }
}

void SSandboxSceneMenu::Toggle(int32 Current)
{
    bOpen = !bOpen;
    Focused = FMath::Max(Current, 0);
}

void SSandboxSceneMenu::MoveFocus(int32 Step, int32 Count)
{
    if (Count > 0)
    {
        Focused = ((Focused + Step) % Count + Count) % Count;
    }
}

int32 SSandboxSceneMenu::TakePicked()
{
    const int32 Taken = Picked;
    Picked = IndexNone;
    if (Taken != IndexNone)
    {
        bOpen = false;
    }
    return Taken;
}

void SSandboxSceneMenu::DrawList(SUIPainter& Painter, TArrayView<const FSandboxScene> Scenes, int32 Current)
{
    const FUIColors& Colors = UI.GetStyle().Colors;

    // A feature's header row comes before its first scene
    const auto StartsFeature = [Scenes](int32 Index)
    {
        return Index == 0 || Scenes[Index].Feature != Scenes[Index - 1].Feature;
    };
    int32 Rows = 0;
    int32 FocusedRow = 0;
    for (int32 Index = 0; Index < Scenes.Num(); ++Index)
    {
        Rows += StartsFeature(Index) ? 2 : 1;
        FocusedRow = Index == Focused ? Rows - 1 : FocusedRow;
    }

    // The rows that fit between the title and the hint; the focused row and its header stay in view
    const float TitleHeight = TitleSize + Padding * 2.0f;
    const float HintHeight = HintSize + Padding * 2.0f;
    const float RoomForRows = Painter.GetSize().Y - Margin * 2.0f - TitleHeight - HintHeight;
    const int32 ShownRows = FMath::Clamp(static_cast<int32>(RoomForRows / RowHeight), 1, Rows);
    FirstRow = FMath::Clamp(FirstRow, FocusedRow - ShownRows + 1, FMath::Max(FocusedRow - 1, 0));
    FirstRow = FMath::Clamp(FirstRow, 0, Rows - ShownRows);

    const FVector2 Corner{Margin, Margin};
    const float Height = TitleHeight + static_cast<float>(ShownRows) * RowHeight + HintHeight;
    Painter.FillRect(Corner, {Width, Height}, Colors.Panel.WithAlpha(240));
    Painter.FillRect(Corner, {Width, TitleHeight}, Colors.PanelHeader);
    Painter.Text(UI.GetToolFont(EUIFont::Title), TitleSize, Corner + FVector2{Padding, Padding}, "Scenes", Colors.Text);

    const FVector2 Mouse = Painter.GetMousePosition();
    int32 Row = 0;
    for (int32 Index = 0; Index < Scenes.Num(); ++Index)
    {
        const FSandboxScene& Scene = Scenes[Index];
        if (StartsFeature(Index))
        {
            if (Row >= FirstRow && Row < FirstRow + ShownRows)
            {
                const FVector2 HeaderAt = Corner + FVector2{Padding, TitleHeight + static_cast<float>(Row - FirstRow) * RowHeight + 6.0f};
                Painter.Text(UI.GetToolFont(EUIFont::Section), HintSize, HeaderAt, Scene.Feature, Colors.TextFaint);
            }
            ++Row;
        }
        if (Row >= FirstRow && Row < FirstRow + ShownRows)
        {
            const FVector2 RowAt = Corner + FVector2{0.0f, TitleHeight + static_cast<float>(Row - FirstRow) * RowHeight};
            const bool bHovered = Painter.IsHovered() && Mouse.X >= RowAt.X && Mouse.X < RowAt.X + Width && Mouse.Y >= RowAt.Y && Mouse.Y < RowAt.Y + RowHeight;
            if (bHovered && Painter.HasMouseMoved())
            {
                Focused = Index;
            }
            if (bHovered && Painter.WasClicked())
            {
                Picked = Index;
            }
            if (Index == Focused)
            {
                Painter.FillRect(RowAt, {Width, RowHeight}, Colors.Hover);
                Painter.FillRect(RowAt, {2.0f, RowHeight}, Colors.Accent);
            }
            else if (Row % 2 == 1)
            {
                Painter.FillRect(RowAt, {Width, RowHeight}, Colors.RowAlt.WithAlpha(160));
            }
            const FColor TextColor = Index == Current ? Colors.Accent : Colors.Text;
            const FVector2 TextAt = RowAt + FVector2{Padding * 2.0f, (RowHeight - TextSize) * 0.5f};
            Painter.Text(UI.GetToolFont(EUIFont::Text), TextSize, TextAt, Scene.Name, TextColor);
        }
        ++Row;
    }

    const FVector2 HintAt = Corner + FVector2{Padding, Height - HintHeight + Padding};
    Painter.Text(UI.GetToolFont(EUIFont::Small), HintSize, HintAt, "Up and Down choose, Enter opens, Tab closes", Colors.TextQuiet);
}
