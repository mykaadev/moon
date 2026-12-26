#include "Editor/FlipbookEditor/Widgets/WFlipbookEditorWidget.h"

#include "Assets/Images/Types/FSpriteSheet.h"
#include "Editor/FlipbookEditor/Libraries/LFlipbookEditorLibrary.h"
#include "Editor/FlipbookEditor/Types/FFlipbookEditorData.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Thumbnails/Libraries/LAssetThumbnailsLibrary.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Pictures/Widgets/WPicturesWidget.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"

// The menu that adds frames
static constexpr FStringView AddMenuId = "FlipbookEditor.Add";

// The timeline's height, its ruler and the row of its events, in UI pixels
static constexpr float TimelineHeight = 176.0f;
static constexpr float RulerHeight = 20.0f;
static constexpr float EventHeight = 20.0f;

// The most UI pixels that one step takes
static constexpr float MaxStepWidth = 72.0f;

// The room around the picture, in UI pixels
static constexpr float PictureMargin = 24.0f;

WFlipbookEditorWidget::WFlipbookEditorWidget(MEditor& InEditor, FFlipbookEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void WFlipbookEditorWidget::Draw(FVector2 Size)
{
    if (!Data.Problem.IsEmpty())
    {
        LUILibrary::BeginRegion("FlipbookEditor.Problem", Size);
        LUILibrary::TextWrapped(FString::Format("The file cannot be read. {}", Data.Problem), EUITone::Error);
        LUILibrary::EndRegion();
        return;
    }
    const float Bottom = LMathLibrary::Min(LUILibrary::Scaled(TimelineHeight), Size.Y * 0.5f);
    LUILibrary::BeginGroup();
    LUILibrary::BeginRegion("FlipbookEditor.Picture", FVector2(Size.X, Size.Y - Bottom - LUILibrary::GetItemSpacing().Y), true);
    DrawBar();
    if (const FString Warning = LFlipbookEditorLibrary::FindWarning(Data, Editor); !Warning.IsEmpty())
    {
        LUILibrary::TextWrapped(Warning, EUITone::Warning);
    }
    DrawPicture();
    LUILibrary::EndRegion();
    DrawTimeline(FVector2(Size.X, LUILibrary::GetAvailableSize().Y));
    LUILibrary::EndGroup();
    RunActions();
}

void WFlipbookEditorWidget::DrawBar()
{
    static constexpr FStringView SpeedNames[] = {"0.5\xC3\x97", "1\xC3\x97", "2\xC3\x97"};
    if (LUILibrary::IconButton(EUIIcon::ChevronLeft, "Previous Frame  (Left)"))
    {
        LFlipbookEditorLibrary::StepBy(Data, -1);
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(Data.bPlaying ? EUIIcon::Pause : EUIIcon::Play, Data.bPlaying ? "Pause  (Space)" : "Play  (Space)"))
    {
        LFlipbookEditorLibrary::TogglePlay(Data);
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::ChevronRight, "Next Frame  (Right)"))
    {
        LFlipbookEditorLibrary::StepBy(Data, 1);
    }
    LUILibrary::SameLine();
    (void)LUILibrary::Segmented("FlipbookEditor.Speed", SpeedNames, Data.Speed);
    LUILibrary::SameLine();
    (void)LUILibrary::Checkbox("Onion Skin", Data.bOnion);
    LUILibrary::Tooltip("Shows the frame before, faintly behind");
    LUILibrary::SameLine();
    (void)LUILibrary::Checkbox("Bounds", Data.bBounds);
    LUILibrary::Tooltip("Shows the box of the piece and its pivot");
}

void WFlipbookEditorWidget::DrawPicture()
{
    const WUICanvasWidget Canvas("FlipbookEditor.Canvas", LUILibrary::GetAvailableSize());
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Edge = LUILibrary::Scaled(8.0f);

    // One place and one size for every frame, so the picture does not jump
    FVector2 Low = FVector2(LMathLibrary::MaxFloat, LMathLibrary::MaxFloat);
    FVector2 High = FVector2(-LMathLibrary::MaxFloat, -LMathLibrary::MaxFloat);
    for (int32 Index = 0; Index < Data.Flipbook.Frames.Num(); ++Index)
    {
        if (const FSpritePiece* const Piece = LFlipbookEditorLibrary::FindPiece(Data, Editor, Index))
        {
            const FVector2 Corner = FVector2(-Piece->Pivot.X * Piece->Size.X, -Piece->Pivot.Y * Piece->Size.Y);
            Low = FVector2(LMathLibrary::Min(Low.X, Corner.X), LMathLibrary::Min(Low.Y, Corner.Y));
            High = FVector2(LMathLibrary::Max(High.X, Corner.X + Piece->Size.X), LMathLibrary::Max(High.Y, Corner.Y + Piece->Size.Y));
        }
    }
    if (Low.X > High.X)
    {
        Canvas.Text(FVector2(Edge, Edge), "Nothing to show yet. Add frames below.", Colors.TextFaint);
        return;
    }
    const FVector2 Room = Canvas.GetSize() - FVector2(LUILibrary::Scaled(PictureMargin), LUILibrary::Scaled(PictureMargin)) * 2.0f;
    const float Scale = LMathLibrary::Max(0.01f, LMathLibrary::Min(Room.X / (High.X - Low.X), Room.Y / (High.Y - Low.Y)));
    const FVector2 Middle = Canvas.GetSize() * 0.5f - (Low + High) * (0.5f * Scale);
    const FVector2 Pivot = FVector2(LMathLibrary::Round(Middle.X), LMathLibrary::Round(Middle.Y));
    WPicturesWidget::DrawChecker(Canvas, Pivot + Low * Scale, Pivot + High * Scale);

    const int32 Step = LFlipbookEditorLibrary::GetStep(Data);
    const int32 Frame = LFlipbooksLibrary::GetFrameAtStep(Data.Flipbook, Step);
    if (Data.bOnion && Data.Flipbook.Frames.Num() > 1)
    {
        const int32 Last = Frame > 0 ? Frame - 1 : Data.Flipbook.Frames.Num() - 1;
        DrawFrame(Canvas, Last, Pivot, Scale, Colors.Accent.WithAlpha(90));
    }
    DrawFrame(Canvas, Frame, Pivot, Scale, FColor::White());
    const FSpritePiece* const Piece = LFlipbookEditorLibrary::FindPiece(Data, Editor, Frame);
    if (Data.bBounds && Piece != nullptr)
    {
        const FVector2 Corner = Pivot - FVector2(Piece->Pivot.X * Piece->Size.X, Piece->Pivot.Y * Piece->Size.Y) * Scale;
        Canvas.StrokeRect(Corner, Corner + Piece->Size * Scale, Colors.Ok);
        Canvas.FillCircle(Pivot, LUILibrary::Scaled(3.0f), Colors.Warning);
    }

    // Where it is, in words
    const float Length = static_cast<float>(LFlipbooksLibrary::GetStepCount(Data.Flipbook)) / Data.Flipbook.FramesPerSecond;
    const FString Words = FString::Format("Frame {} of {}  \xC2\xB7  {}  \xC2\xB7  {:.2f} s long", Frame + 1, Data.Flipbook.Frames.Num(),
        Data.Flipbook.Frames[Frame].Piece, Length);
    Canvas.Text(FVector2(Edge, Edge), Words, Colors.TextMuted);
    if (const FString& Event = Data.Flipbook.Frames[Frame].Event; !Event.IsEmpty())
    {
        Canvas.Text(FVector2(Edge, Edge + LUILibrary::GetLineHeight(EUIFont::Text) * 1.3f), FString::Format("Event: {}", Event), Colors.Warning);
    }
}

void WFlipbookEditorWidget::DrawFrame(const WUICanvasWidget& Canvas, int32 Index, FVector2 Pivot, float Scale, FColor Tint) const
{
    const FSpritePiece* const Piece = LFlipbookEditorLibrary::FindPiece(Data, Editor, Index);
    const TSharedPtr<ATextureAsset> Picture = LAssetThumbnailsLibrary::FindPicture(Editor, Data.Flipbook.Texture);
    if (Piece == nullptr || !Picture.IsValid())
    {
        return;
    }
    WPicturesWidget::DrawPiece(Canvas, *Picture, *Piece, Pivot, Scale, false, Tint);
}

void WFlipbookEditorWidget::DrawTimeline(FVector2 Size)
{
    LUILibrary::BeginRegion("FlipbookEditor.Timeline", Size, true);
    LUILibrary::AlignToFields();
    LUILibrary::TextInFont("Timeline", EUIFont::Strong);
    LUILibrary::SameLine();
    if (LUILibrary::Button("Add Frames", EUIButton::Secondary, EUIIcon::Plus))
    {
        LUILibrary::OpenPopupMenu(AddMenuId);
    }
    LUILibrary::Tooltip("Adds pieces of the texture after the chosen frame");
    if (LUILibrary::BeginPopupMenu(AddMenuId))
    {
        const auto Run = [this](const FMenuItem& Item, const FMenuChoice&) -> TResult<FString>
        {
            LFlipbookEditorLibrary::AddFrames(Data, Editor, Item);
            return FString();
        };
        const TArray<FMenuItem> Items = LFlipbookEditorLibrary::BuildAddMenu(Data, Editor);
        WMenuListWidget::DrawAndRun(Items, Run);
        LUILibrary::EndPopupMenu();
    }
    if (LFlipbookEditorLibrary::FindChosen(Data) != nullptr)
    {
        LUILibrary::SameLine();
        if (LUILibrary::IconButton(EUIIcon::ChevronLeft, "Move Frame Earlier"))
        {
            LFlipbookEditorLibrary::Move(Data, -1);
        }
        LUILibrary::SameLine();
        if (LUILibrary::IconButton(EUIIcon::ChevronRight, "Move Frame Later"))
        {
            LFlipbookEditorLibrary::Move(Data, 1);
        }
        LUILibrary::SameLine();
        if (LUILibrary::IconButton(EUIIcon::Copy, "Duplicate the chosen frame  (Ctrl D)"))
        {
            LFlipbookEditorLibrary::Duplicate(Data);
        }
        LUILibrary::SameLine();
        if (LUILibrary::IconButton(EUIIcon::Trash, "Delete the chosen frame  (Del)"))
        {
            LFlipbookEditorLibrary::Delete(Data);
        }
    }
    DrawFrames();
    LUILibrary::EndRegion();
}

void WFlipbookEditorWidget::DrawFrames()
{
    const WUICanvasWidget Canvas("FlipbookEditor.Frames", LUILibrary::GetAvailableSize());
    const int32 Length = LFlipbooksLibrary::GetLength(Data.Flipbook);
    if (Length == 0)
    {
        return;
    }
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FVector2 Size = Canvas.GetSize();
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float StepWidth = LMathLibrary::Min(LUILibrary::Scaled(MaxStepWidth), Size.X / static_cast<float>(Length));
    const float Top = LUILibrary::Scaled(RulerHeight);
    const float Bottom = Size.Y - LUILibrary::Scaled(EventHeight);
    const int32 Place = LFlipbooksLibrary::GetPlaceAtStep(Data.Flipbook, LFlipbookEditorLibrary::GetStep(Data));
    Canvas.FillRect(FVector2(0.0f, 0.0f), FVector2(StepWidth * static_cast<float>(Length), Top), Colors.PanelHeader);
    for (int32 Step = 0; Step < Length; ++Step)
    {
        // Every number when it fits, else each fifth
        const float X = StepWidth * static_cast<float>(Step);
        if (StepWidth >= LUILibrary::Scaled(24.0f) || Step % 5 == 0)
        {
            Canvas.Text(FVector2(X + LUILibrary::Scaled(3.0f), LUILibrary::Scaled(2.0f)), FString::Format("{}", Step + 1), Colors.TextFaint);
        }
        Canvas.Line(FVector2(X, Top * 0.6f), FVector2(X, Top), Colors.Line);
    }
    int32 Start = 0;
    for (int32 Index = 0; Index < Data.Flipbook.Frames.Num(); ++Index)
    {
        const FFlipbookFrame& Frame = Data.Flipbook.Frames[Index];
        const int32 Steps = LMathLibrary::Max(Frame.Length, 1);
        const FVector2 Min = FVector2(StepWidth * static_cast<float>(Start), Top);
        const FVector2 Max = FVector2(StepWidth * static_cast<float>(Start + Steps) - 2.0f, Bottom);
        const bool bShown = Place >= Start && Place < Start + Steps;
        const bool bChosen = Index == Data.Selected;
        Canvas.FillRect(Min, Max, bShown ? Colors.Hover : Colors.Field, LUILibrary::Scaled(2.0f));
        if (const FSpritePiece* const Piece = LFlipbookEditorLibrary::FindPiece(Data, Editor, Index))
        {
            const FVector2 Room = Max - Min - FVector2(4.0f, 4.0f);
            const float Scale = LMathLibrary::Max(LMathLibrary::Min(Room.X / Piece->Size.X, Room.Y / Piece->Size.Y), 0.01f);
            const FVector2 Corner = (Min + Max - Piece->Size * Scale) * 0.5f;
            DrawFrame(Canvas, Index, Corner + FVector2(Piece->Pivot.X * Piece->Size.X, Piece->Pivot.Y * Piece->Size.Y) * Scale, Scale, FColor::White());
        }
        else
        {
            Canvas.Icon(EUIIcon::TriangleAlert, (Min + Max) * 0.5f, LUILibrary::Scaled(16.0f), Colors.Warning);
        }
        Canvas.StrokeRect(Min, Max, bChosen ? Colors.Accent : Colors.Line, bChosen ? 2.0f : 1.0f, LUILibrary::Scaled(2.0f));
        if (!Frame.Event.IsEmpty())
        {
            Canvas.FillCircle(FVector2(Min.X + LUILibrary::Scaled(5.0f), Bottom + LUILibrary::Scaled(EventHeight * 0.5f)), LUILibrary::Scaled(3.0f), Colors.Warning);
            Canvas.Text(FVector2(Min.X + LUILibrary::Scaled(12.0f), Bottom + LUILibrary::Scaled(2.0f)), Frame.Event, Colors.TextMuted);
        }
        if (Data.Press.IsSet() && Data.Press->Y >= Top && Data.Press->X >= Min.X && Data.Press->X < Max.X + 2.0f)
        {
            Data.Selected = Index;
            LFlipbookEditorLibrary::GoTo(Data, Start);
        }
        Start += Steps;
    }
    Data.Press = Canvas.WasClicked() ? TOptional<FVector2>(Mouse) : TOptional<FVector2>();

    // The playhead, which a drag on the ruler moves
    const float Head = StepWidth * (static_cast<float>(Place) + 0.5f);
    Canvas.Line(FVector2(Head, 0.0f), FVector2(Head, Bottom), Colors.Accent, LUILibrary::Scaled(1.5f));
    if (Canvas.IsDragging(EUIMouseButton::Left) && Mouse.Y < Top)
    {
        LFlipbookEditorLibrary::GoTo(Data, LMathLibrary::Clamp(static_cast<int32>(Mouse.X / StepWidth), 0, Length - 1));
    }
}

void WFlipbookEditorWidget::RunActions()
{
    if (!LUILibrary::IsPanelFocused())
    {
        return;
    }
    for (const FStringView Key : {FStringView("Space"), FStringView("Left"), FStringView("Right"), FStringView("Ctrl D"), FStringView("Del")})
    {
        LUILibrary::HoldShortcut(Key);
    }
    if (LUILibrary::IsShortcutPressed("Space"))
    {
        LFlipbookEditorLibrary::TogglePlay(Data);
    }
    if (LUILibrary::IsShortcutPressed("Left"))
    {
        LFlipbookEditorLibrary::StepBy(Data, -1);
    }
    if (LUILibrary::IsShortcutPressed("Right"))
    {
        LFlipbookEditorLibrary::StepBy(Data, 1);
    }
    if (LUILibrary::IsShortcutPressed("Ctrl D"))
    {
        LFlipbookEditorLibrary::Duplicate(Data);
    }
    if (LUILibrary::IsShortcutPressed("Del"))
    {
        LFlipbookEditorLibrary::Delete(Data);
    }
}
