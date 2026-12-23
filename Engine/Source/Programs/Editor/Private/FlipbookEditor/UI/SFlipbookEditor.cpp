#include "FlipbookEditor/UI/SFlipbookEditor.h"

#include "Common/UI/SPictures.h"
#include "FlipbookEditor/Data/FFlipbookEditorData.h"
#include "FlipbookEditor/Library/FFlipbookEditor.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "Images/Data/FSpriteSheet.h"
#include "MEditor.h"
#include "Menus/UI/SMenuList.h"
#include "Rendering/MTexture.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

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

SFlipbookEditor::SFlipbookEditor(MEditor& InEditor, FFlipbookEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void SFlipbookEditor::Draw(FVector2 Size)
{
    if (!Data.Problem.IsEmpty())
    {
        SUI::BeginRegion("FlipbookEditor.Problem", Size);
        SUI::TextWrapped(FString::Format("The file cannot be read. {}", Data.Problem), EUITone::Error);
        SUI::EndRegion();
        return;
    }
    const float Bottom = FMath::Min(SUI::Scaled(TimelineHeight), Size.Y * 0.5f);
    SUI::BeginGroup();
    SUI::BeginRegion("FlipbookEditor.Picture", FVector2(Size.X, Size.Y - Bottom - SUI::GetItemSpacing().Y), true);
    DrawBar();
    if (const FString Warning = FFlipbookEditor::FindWarning(Data, Editor); !Warning.IsEmpty())
    {
        SUI::TextWrapped(Warning, EUITone::Warning);
    }
    DrawPicture();
    SUI::EndRegion();
    DrawTimeline(FVector2(Size.X, SUI::GetAvailableSize().Y));
    SUI::EndGroup();
    RunActions();
}

void SFlipbookEditor::DrawBar()
{
    static constexpr FStringView SpeedNames[] = {"0.5\xC3\x97", "1\xC3\x97", "2\xC3\x97"};
    if (SUI::IconButton(EUIIcon::ChevronLeft, "Previous Frame  (Left)"))
    {
        FFlipbookEditor::StepBy(Data, -1);
    }
    SUI::SameLine();
    if (SUI::IconButton(Data.bPlaying ? EUIIcon::Pause : EUIIcon::Play, Data.bPlaying ? "Pause  (Space)" : "Play  (Space)"))
    {
        FFlipbookEditor::TogglePlay(Data);
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::ChevronRight, "Next Frame  (Right)"))
    {
        FFlipbookEditor::StepBy(Data, 1);
    }
    SUI::SameLine();
    (void)SUI::Segmented("FlipbookEditor.Speed", SpeedNames, Data.Speed);
    SUI::SameLine();
    (void)SUI::Checkbox("Onion Skin", Data.bOnion);
    SUI::Tooltip("Shows the frame before, faintly behind");
    SUI::SameLine();
    (void)SUI::Checkbox("Bounds", Data.bBounds);
    SUI::Tooltip("Shows the box of the piece and its pivot");
}

void SFlipbookEditor::DrawPicture()
{
    const SUICanvas Canvas("FlipbookEditor.Canvas", SUI::GetAvailableSize());
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Edge = SUI::Scaled(8.0f);

    // One place and one size for every frame, so the picture does not jump
    FVector2 Low = FVector2(FMath::MaxFloat, FMath::MaxFloat);
    FVector2 High = FVector2(-FMath::MaxFloat, -FMath::MaxFloat);
    for (int32 Index = 0; Index < Data.Flipbook.Frames.Num(); ++Index)
    {
        if (const FSpritePiece* const Piece = FFlipbookEditor::FindPiece(Data, Editor, Index))
        {
            const FVector2 Corner = FVector2(-Piece->Pivot.X * Piece->Size.X, -Piece->Pivot.Y * Piece->Size.Y);
            Low = FVector2(FMath::Min(Low.X, Corner.X), FMath::Min(Low.Y, Corner.Y));
            High = FVector2(FMath::Max(High.X, Corner.X + Piece->Size.X), FMath::Max(High.Y, Corner.Y + Piece->Size.Y));
        }
    }
    if (Low.X > High.X)
    {
        Canvas.Text(FVector2(Edge, Edge), "Nothing to show yet. Add frames below.", Colors.TextFaint);
        return;
    }
    const FVector2 Room = Canvas.GetSize() - FVector2(SUI::Scaled(PictureMargin), SUI::Scaled(PictureMargin)) * 2.0f;
    const float Scale = FMath::Max(0.01f, FMath::Min(Room.X / (High.X - Low.X), Room.Y / (High.Y - Low.Y)));
    const FVector2 Middle = Canvas.GetSize() * 0.5f - (Low + High) * (0.5f * Scale);
    const FVector2 Pivot = FVector2(FMath::Round(Middle.X), FMath::Round(Middle.Y));
    SPictures::DrawChecker(Canvas, Pivot + Low * Scale, Pivot + High * Scale);

    const int32 Step = FFlipbookEditor::GetStep(Data);
    const int32 Frame = FFlipbooks::GetFrameAtStep(Data.Flipbook, Step);
    if (Data.bOnion && Data.Flipbook.Frames.Num() > 1)
    {
        const int32 Last = Frame > 0 ? Frame - 1 : Data.Flipbook.Frames.Num() - 1;
        DrawFrame(Canvas, Last, Pivot, Scale, Colors.Accent.WithAlpha(90));
    }
    DrawFrame(Canvas, Frame, Pivot, Scale, FColor::White());
    const FSpritePiece* const Piece = FFlipbookEditor::FindPiece(Data, Editor, Frame);
    if (Data.bBounds && Piece != nullptr)
    {
        const FVector2 Corner = Pivot - FVector2(Piece->Pivot.X * Piece->Size.X, Piece->Pivot.Y * Piece->Size.Y) * Scale;
        Canvas.StrokeRect(Corner, Corner + Piece->Size * Scale, Colors.Ok);
        Canvas.FillCircle(Pivot, SUI::Scaled(3.0f), Colors.Warning);
    }

    // Where it is, in words
    const float Length = static_cast<float>(FFlipbooks::GetStepCount(Data.Flipbook)) / Data.Flipbook.FramesPerSecond;
    const FString Words = FString::Format("Frame {} of {}  \xC2\xB7  {}  \xC2\xB7  {:.2f} s long", Frame + 1, Data.Flipbook.Frames.Num(),
        Data.Flipbook.Frames[Frame].Piece, Length);
    Canvas.Text(FVector2(Edge, Edge), Words, Colors.TextMuted);
    if (const FString& Event = Data.Flipbook.Frames[Frame].Event; !Event.IsEmpty())
    {
        Canvas.Text(FVector2(Edge, Edge + SUI::GetLineHeight(EUIFont::Text) * 1.3f), FString::Format("Event: {}", Event), Colors.Warning);
    }
}

void SFlipbookEditor::DrawFrame(const SUICanvas& Canvas, int32 Index, FVector2 Pivot, float Scale, FColor Tint) const
{
    const FSpritePiece* const Piece = FFlipbookEditor::FindPiece(Data, Editor, Index);
    const TSharedPtr<MTexture> Picture = FAssetThumbnails::FindPicture(Editor, Data.Flipbook.Texture);
    if (Piece == nullptr || !Picture.IsValid())
    {
        return;
    }
    const FVector2 Whole = Picture->GetSize();
    const FVector2 End = Piece->Position + Piece->Size;
    const FVector2 Corner = Pivot - FVector2(Piece->Pivot.X * Piece->Size.X, Piece->Pivot.Y * Piece->Size.Y) * Scale;
    Canvas.SetSharpPixels(Picture->HasSharpPixels());
    Canvas.ImagePart(Picture->GetUITextureId(), Corner, Corner + Piece->Size * Scale,
        FVector2(Piece->Position.X / Whole.X, Piece->Position.Y / Whole.Y), FVector2(End.X / Whole.X, End.Y / Whole.Y), Tint);
    Canvas.SetSharpPixels(false);
}

void SFlipbookEditor::DrawTimeline(FVector2 Size)
{
    SUI::BeginRegion("FlipbookEditor.Timeline", Size, true);
    SUI::AlignToFields();
    SUI::TextInFont("Timeline", EUIFont::Strong);
    SUI::SameLine();
    if (SUI::Button("Add Frames", EUIButton::Secondary, EUIIcon::Plus))
    {
        SUI::OpenPopupMenu(AddMenuId);
    }
    SUI::Tooltip("Adds pieces of the texture after the chosen frame");
    if (SUI::BeginPopupMenu(AddMenuId))
    {
        const auto Run = [this](const FMenuItem& Item, const FMenuChoice&) -> TResult<FString>
        {
            FFlipbookEditor::AddFrames(Data, Editor, Item);
            return FString();
        };
        const TArray<FMenuItem> Items = FFlipbookEditor::BuildAddMenu(Data, Editor);
        SMenuList::DrawAndRun(Items, Run);
        SUI::EndPopupMenu();
    }
    if (FFlipbookEditor::FindChosen(Data) != nullptr)
    {
        SUI::SameLine();
        if (SUI::IconButton(EUIIcon::ChevronLeft, "Move Frame Earlier"))
        {
            FFlipbookEditor::Move(Data, -1);
        }
        SUI::SameLine();
        if (SUI::IconButton(EUIIcon::ChevronRight, "Move Frame Later"))
        {
            FFlipbookEditor::Move(Data, 1);
        }
        SUI::SameLine();
        if (SUI::IconButton(EUIIcon::Copy, "Duplicate the chosen frame  (Ctrl D)"))
        {
            FFlipbookEditor::Duplicate(Data);
        }
        SUI::SameLine();
        if (SUI::IconButton(EUIIcon::Trash, "Delete the chosen frame  (Del)"))
        {
            FFlipbookEditor::Delete(Data);
        }
    }
    DrawFrames();
    SUI::EndRegion();
}

void SFlipbookEditor::DrawFrames()
{
    const SUICanvas Canvas("FlipbookEditor.Frames", SUI::GetAvailableSize());
    const int32 Length = FFlipbooks::GetLength(Data.Flipbook);
    if (Length == 0)
    {
        return;
    }
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Size = Canvas.GetSize();
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float StepWidth = FMath::Min(SUI::Scaled(MaxStepWidth), Size.X / static_cast<float>(Length));
    const float Top = SUI::Scaled(RulerHeight);
    const float Bottom = Size.Y - SUI::Scaled(EventHeight);
    const int32 Place = FFlipbooks::GetPlaceAtStep(Data.Flipbook, FFlipbookEditor::GetStep(Data));
    Canvas.FillRect(FVector2(0.0f, 0.0f), FVector2(StepWidth * static_cast<float>(Length), Top), Colors.PanelHeader);
    for (int32 Step = 0; Step < Length; ++Step)
    {
        // Every number when it fits, else each fifth
        const float X = StepWidth * static_cast<float>(Step);
        if (StepWidth >= SUI::Scaled(24.0f) || Step % 5 == 0)
        {
            Canvas.Text(FVector2(X + SUI::Scaled(3.0f), SUI::Scaled(2.0f)), FString::Format("{}", Step + 1), Colors.TextFaint);
        }
        Canvas.Line(FVector2(X, Top * 0.6f), FVector2(X, Top), Colors.Line);
    }
    int32 Start = 0;
    for (int32 Index = 0; Index < Data.Flipbook.Frames.Num(); ++Index)
    {
        const FFlipbookFrame& Frame = Data.Flipbook.Frames[Index];
        const int32 Steps = FMath::Max(Frame.Length, 1);
        const FVector2 Min = FVector2(StepWidth * static_cast<float>(Start), Top);
        const FVector2 Max = FVector2(StepWidth * static_cast<float>(Start + Steps) - 2.0f, Bottom);
        const bool bShown = Place >= Start && Place < Start + Steps;
        const bool bChosen = Index == Data.Selected;
        Canvas.FillRect(Min, Max, bShown ? Colors.Hover : Colors.Field, SUI::Scaled(2.0f));
        if (const FSpritePiece* const Piece = FFlipbookEditor::FindPiece(Data, Editor, Index))
        {
            const FVector2 Room = Max - Min - FVector2(4.0f, 4.0f);
            const float Scale = FMath::Max(FMath::Min(Room.X / Piece->Size.X, Room.Y / Piece->Size.Y), 0.01f);
            const FVector2 Corner = (Min + Max - Piece->Size * Scale) * 0.5f;
            DrawFrame(Canvas, Index, Corner + FVector2(Piece->Pivot.X * Piece->Size.X, Piece->Pivot.Y * Piece->Size.Y) * Scale, Scale, FColor::White());
        }
        else
        {
            Canvas.Icon(EUIIcon::TriangleAlert, (Min + Max) * 0.5f, SUI::Scaled(16.0f), Colors.Warning);
        }
        Canvas.StrokeRect(Min, Max, bChosen ? Colors.Accent : Colors.Line, bChosen ? 2.0f : 1.0f, SUI::Scaled(2.0f));
        if (!Frame.Event.IsEmpty())
        {
            Canvas.FillCircle(FVector2(Min.X + SUI::Scaled(5.0f), Bottom + SUI::Scaled(EventHeight * 0.5f)), SUI::Scaled(3.0f), Colors.Warning);
            Canvas.Text(FVector2(Min.X + SUI::Scaled(12.0f), Bottom + SUI::Scaled(2.0f)), Frame.Event, Colors.TextMuted);
        }
        if (Data.Press.IsSet() && Data.Press->Y >= Top && Data.Press->X >= Min.X && Data.Press->X < Max.X + 2.0f)
        {
            Data.Selected = Index;
            FFlipbookEditor::GoTo(Data, Start);
        }
        Start += Steps;
    }
    Data.Press = Canvas.WasClicked() ? TOptional<FVector2>(Mouse) : TOptional<FVector2>();

    // The playhead, which a drag on the ruler moves
    const float Head = StepWidth * (static_cast<float>(Place) + 0.5f);
    Canvas.Line(FVector2(Head, 0.0f), FVector2(Head, Bottom), Colors.Accent, SUI::Scaled(1.5f));
    if (Canvas.IsDragging(EUIMouseButton::Left) && Mouse.Y < Top)
    {
        FFlipbookEditor::GoTo(Data, FMath::Clamp(static_cast<int32>(Mouse.X / StepWidth), 0, Length - 1));
    }
}

void SFlipbookEditor::RunActions()
{
    if (!SUI::IsPanelFocused())
    {
        return;
    }
    for (const FStringView Key : {FStringView("Space"), FStringView("Left"), FStringView("Right"), FStringView("Ctrl D"), FStringView("Del")})
    {
        SUI::HoldShortcut(Key);
    }
    if (SUI::IsShortcutPressed("Space"))
    {
        FFlipbookEditor::TogglePlay(Data);
    }
    if (SUI::IsShortcutPressed("Left"))
    {
        FFlipbookEditor::StepBy(Data, -1);
    }
    if (SUI::IsShortcutPressed("Right"))
    {
        FFlipbookEditor::StepBy(Data, 1);
    }
    if (SUI::IsShortcutPressed("Ctrl D"))
    {
        FFlipbookEditor::Duplicate(Data);
    }
    if (SUI::IsShortcutPressed("Del"))
    {
        FFlipbookEditor::Delete(Data);
    }
}
