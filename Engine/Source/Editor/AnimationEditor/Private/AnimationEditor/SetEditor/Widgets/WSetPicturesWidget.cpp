#include "AnimationEditor/SetEditor/Widgets/WSetPicturesWidget.h"

#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "AnimationEditor/SetEditor/Libraries/LSetEditorLibrary.h"
#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Pictures/Widgets/WPicturesWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Types/FWorldAssetTypes.h"

// The menu of a picture
static constexpr FStringView PictureMenuId = "SetEditor.Picture";

// The side of a cell, the height of the arrows and the width of the names of the layers, in UI pixels
static constexpr float CellSize = 62.0f;
static constexpr float ArrowHeight = 20.0f;
static constexpr float NameWidth = 72.0f;

float WSetPicturesWidget::GetHeight(const FSetEditorData& Data)
{
    // Three rows at most; the others scroll
    const FAnimationSequence* const Shown = LSetEditorLibrary::FindShown(Data);
    const float Rows = LMathLibrary::Min(static_cast<float>(LMathLibrary::Max(Data.Merged.Layers.Num(), 1)), 3.0f);
    return LUILibrary::Scaled(Rows * CellSize + (Shown != nullptr && Shown->Directions > 1 ? ArrowHeight : 0.0f)) + LUILibrary::GetPanelMargin() * 2.0f;
}

void WSetPicturesWidget::Draw(FSetEditorData& Data, IEditorContext& Editor, FVector2 Size)
{
    LUILibrary::BeginRegion("SetEditor.Pictures", Size, true);
    if (const FAnimationSequence* const Shown = LSetEditorLibrary::FindShown(Data))
    {
        DrawCells(Data, Editor, *Shown);
    }
    if (LUILibrary::BeginPopupMenu(PictureMenuId))
    {
        const TArray<FMenuItem> Items = LSetEditorLibrary::BuildPictureMenu(Data);
        WMenuListWidget::DrawAndRun(Items, [&Data, &Editor](const FMenuItem& Item, const FMenuChoice&) -> TResult<FString>
        {
            LSetEditorLibrary::RunAction(Data, Editor, Item);
            return FString();
        });
        LUILibrary::EndPopupMenu();
    }
    LUILibrary::EndRegion();
}

void WSetPicturesWidget::DrawCells(FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const TArray<FString> Layers = LAnimationSetsLibrary::GetLayerKeys(Data.Merged);
    const float Left = Data.Merged.Layers.IsEmpty() ? 0.0f : LUILibrary::Scaled(NameWidth);
    const float Top = Sequence.Directions > 1 ? LUILibrary::Scaled(ArrowHeight) : 0.0f;
    const FVector2 Room = LUILibrary::GetAvailableSize();
    const float Cell = LMathLibrary::Clamp((Room.X - Left) / static_cast<float>(Sequence.Directions), LUILibrary::Scaled(28.0f), LUILibrary::Scaled(CellSize));
    const float Row = LUILibrary::Scaled(CellSize);
    const WUICanvasWidget Canvas("SetEditor.Cells", FVector2(Room.X, LMathLibrary::Max(Room.Y, Top + Row * static_cast<float>(Layers.Num()))));
    if (Top > 0.0f)
    {
        DrawDirections(Canvas, Data, Sequence, Left, Cell);
    }
    for (int32 Index = 0; Index < Layers.Num(); ++Index)
    {
        const float Y = Top + Row * static_cast<float>(Index);
        if (Left > 0.0f)
        {
            Canvas.TextInBox(FVector2(LUILibrary::Scaled(4.0f), Y + Row * 0.5f - LUILibrary::GetLineHeight(EUIFont::Text) * 0.5f), FVector2(Left - LUILibrary::Scaled(4.0f), Y + Row), Data.Merged.Layers[Index],
                Colors.TextMuted);
        }
        for (int32 Direction = 0; Direction < Sequence.Directions; ++Direction)
        {
            const float X = Left + Cell * static_cast<float>(Direction);
            DrawCell(Canvas, Data, Editor, Sequence, Layers[Index], Direction, FVector2(X + 1.0f, Y + 1.0f), FVector2(X + Cell - 1.0f, Y + Row - 1.0f));
        }
    }

    // The cell under the mouse is chosen, gets a menu or takes a flipbook
    const FVector2 Mouse = Canvas.GetMousePosition();
    const int32 Column = static_cast<int32>(LMathLibrary::Floor((Mouse.X - Left) / Cell));
    const int32 Line = static_cast<int32>(LMathLibrary::Floor((Mouse.Y - Top) / Row));
    const bool bCell = Column >= 0 && Column < Sequence.Directions && Layers.IsValidIndex(Line);
    const FUIDrop Drop = Canvas.GetDrop(FEditorMenus::AssetDrag.GetText());
    if (Drop.bDropped && bCell)
    {
        const TOptional<FAssetId> Id = FAssetId::Parse(Drop.Payload);
        const FAssetEntry* const Entry = Id.IsSet() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Id.GetValue()) : nullptr;
        if (Entry != nullptr && Entry->Type == FWorldAssetTypes::Flipbook)
        {
            LSetEditorLibrary::SetFlipbook(Data, Layers[Line], Column, Entry->Id);
        }
        else
        {
            LUILibrary::Notify(EUINotify::Warning, "Only a flipbook can show here. Cut the texture and make a flipbook of its pieces.");
        }
    }
    if ((Canvas.WasClicked() || Canvas.WasRightClicked()) && Column >= 0 && Column < Sequence.Directions)
    {
        FSetChoice Choice = Data.Choice;
        Choice.Direction = Column;
        if (bCell)
        {
            Choice.Part = ESetPart::Picture;
            Choice.Layer = Layers[Line];
        }
        Data.Next = Choice;
        Data.MenuChoice = MoveTemp(Choice);
        if (Canvas.WasRightClicked() && bCell)
        {
            LUILibrary::OpenPopupMenu(PictureMenuId);
        }
    }
}

void WSetPicturesWidget::DrawDirections(const WUICanvasWidget& Canvas, const FSetEditorData& Data, const FAnimationSequence& Sequence, float Left, float Cell)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Reach = LUILibrary::Scaled(6.0f);
    for (int32 Direction = 0; Direction < Sequence.Directions; ++Direction)
    {
        const float Angle = LMathLibrary::DegreesToRadians(Sequence.FirstAngle + 360.0f * static_cast<float>(Direction) / static_cast<float>(Sequence.Directions));
        const FVector2 Way = FVector2(LMathLibrary::Cos(Angle), -LMathLibrary::Sin(Angle));
        const FVector2 Across = FVector2(-Way.Y, Way.X);
        const FVector2 Middle = FVector2(Left + Cell * (static_cast<float>(Direction) + 0.5f), LUILibrary::Scaled(ArrowHeight * 0.5f));
        const FColor Color = Direction == Data.Choice.Direction ? Colors.Accent : Colors.TextMuted;
        const FVector2 Tip = Middle + Way * Reach;
        Canvas.Line(Middle - Way * Reach, Tip, Color, LUILibrary::Scaled(1.5f));
        Canvas.Line(Tip, Tip - Way * (Reach * 0.7f) + Across * (Reach * 0.6f), Color, LUILibrary::Scaled(1.5f));
        Canvas.Line(Tip, Tip - Way * (Reach * 0.7f) - Across * (Reach * 0.6f), Color, LUILibrary::Scaled(1.5f));
    }
}

void WSetPicturesWidget::DrawCell(const WUICanvasWidget& Canvas, FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence, FStringView Layer, int32 Direction, FVector2 Min,
    FVector2 Max)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const bool bChosen = Data.Choice.Part == ESetPart::Picture && Data.Choice.Layer == Layer && Data.Choice.Direction == Direction;
    Canvas.FillRect(Min, Max, Direction == Data.Choice.Direction && Sequence.Directions > 1 ? Colors.Hover : Colors.Field, LUILibrary::Scaled(3.0f));

    // A picture that is not of this cell shows faintly: the base has it, or the nearest direction lends it
    const bool bOwn = LSetEditorLibrary::FindOwnPicture(Data, Layer, Direction) != nullptr;
    const FSequencePicture* const Picture = LAnimationSetsLibrary::FindPicture(Sequence, Layer, Direction);
    const bool bLent = Picture != nullptr && Picture->Direction != Direction;
    CSpriteComponent Sprite;
    const float Share = LMathLibrary::Min(Data.Time / LSetEditorLibrary::GetLength(Data, Editor), 1.0f);
    if (Picture != nullptr && LSetEditorLibrary::ShowSprite(Data, Editor, Layer, Direction, 0.0f, Sprite) != nullptr)
    {
        // The first frame says how large, so the picture does not breathe
        const FSpriteShape Shape = Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>().FindShape(Sprite, FVector::One());
        const FVector2 Room = Max - Min - FVector2(LUILibrary::Scaled(8.0f), LUILibrary::Scaled(8.0f));
        const float Scale = LMathLibrary::Min(Room.X / LMathLibrary::Max(LMathLibrary::Abs(Shape.Size.X), 0.01f), Room.Y / LMathLibrary::Max(LMathLibrary::Abs(Shape.Size.Y), 0.01f));
        (void)LSetEditorLibrary::ShowSprite(Data, Editor, Layer, Direction, Share, Sprite);
        (void)WPicturesWidget::DrawSprite(Canvas, Editor.GetApplication(), Sprite, (Min + Max) * 0.5f - Shape.Middle * Scale, Scale,
            FColor::White().WithAlpha(bLent ? 60 : (bOwn ? 255 : 140)));
    }
    else
    {
        Canvas.Icon(EUIIcon::Plus, (Min + Max) * 0.5f, LUILibrary::Scaled(14.0f), Colors.TextFaint);
    }
    if (Picture != nullptr && Picture->bMirror && !bLent)
    {
        Canvas.Text(FVector2(Min.X + LUILibrary::Scaled(4.0f), Max.Y - LUILibrary::GetLineHeight(EUIFont::Text)), "M", Colors.TextMuted);
    }
    const FVector2 Mouse = Canvas.GetMousePosition();
    const bool bHovered = Canvas.IsHovered() && Mouse.X >= Min.X && Mouse.X < Max.X && Mouse.Y >= Min.Y && Mouse.Y < Max.Y;
    Canvas.StrokeRect(Min, Max, bChosen ? Colors.Accent : (bHovered ? Colors.TextMuted : Colors.Line), LUILibrary::Scaled(bChosen ? 1.5f : 1.0f), LUILibrary::Scaled(3.0f));
    Canvas.Record("Picture", FString::Format("{}.{}", Layer, Direction), Min, Max, "", bHovered);
    if (bHovered && !bChosen)
    {
        LUILibrary::Tooltip(Picture == nullptr ? FString("Drop a flipbook here")
                : bLent                 ? FString("This direction has no picture, so it shows the nearest one.\nDrop a flipbook here to give it its own.")
                : bOwn                  ? FString("Click to change the picture. The right button has more.")
                                        : FString("From the base.\nDrop a flipbook here to show another one in this set."));
    }
}
