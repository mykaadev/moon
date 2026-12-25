#include "SpriteEditor/UI/SSpriteEditor.h"

#include "Commands/MCommandArguments.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "Menus/Library/FMenus.h"
#include "Menus/UI/SMenuList.h"
#include "Pictures/UI/SPictures.h"
#include "Properties/PropertiesTypes.h"
#include "Properties/UI/SPropertyTable.h"
#include "Rendering/MTexture.h"
#include "SpriteEditor/Data/FSpriteEditorData.h"
#include "SpriteEditor/Library/FSpriteEditor.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

// The menu of the chosen pieces
static constexpr FStringView MenuId = "SpriteEditor.Piece";

// The picture's share of the height; the table gets the rest
static constexpr float PictureShare = 0.64f;

// The room around a picture that fits, and half the side of the handle, in UI pixels
static constexpr float PictureMargin = 16.0f;
static constexpr float HandleHalf = 4.0f;

// The most points for each pixel, and how much one turn of the wheel zooms
static constexpr float MaxZoom = 64.0f;
static constexpr float WheelZoom = 1.2f;

// The pivots that most pieces use, in the order of the buttons
static constexpr FStringView PivotNames[] = {"Bottom", "Center", "Top Left"};
static constexpr FStringView PivotTips[] = {"Bottom\nThe sprite stands on its point, at the middle of its bottom edge.",
    "Center\nThe sprite's point is its middle.", "Top Left\nThe sprite's point is its top left corner."};
static constexpr FVector2 Pivots[] = {FVector2(0.5f, 1.0f), FVector2(0.5f, 0.5f), FVector2(0.0f, 0.0f)};

SSpriteEditor::SSpriteEditor(MEditor& InEditor, FSpriteEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void SSpriteEditor::Draw(FVector2 Size)
{
    const TSharedPtr<MTexture> Picture = FAssetThumbnails::FindPicture(Editor, Data.Asset);
    if (!Picture.IsValid())
    {
        SUI::BeginRegion("SpriteEditor.Problem", Size);
        SUI::TextWrapped("The picture cannot be read. The Output Log says why.", EUITone::Error);
        SUI::EndRegion();
        return;
    }
    const float Top = FMath::Round(Size.Y * PictureShare);
    SUI::BeginGroup();
    SUI::BeginRegion("SpriteEditor.Picture", FVector2(Size.X, Top), true);
    DrawBar(Picture->GetSize());
    DrawPicture(*Picture);
    SUI::EndRegion();
    DrawTable(FVector2(Size.X, SUI::GetAvailableSize().Y));
    SUI::EndGroup();
    RunActions();
}

void SSpriteEditor::DrawBar(FVector2 PictureSize)
{
    static constexpr FStringView Cuts[] = {"Grid", "Auto", "By Hand"};
    static constexpr FStringView CutTips[] = {"Grid\nCuts the picture into equal cells.", "Auto\nPuts a box around each thing that is drawn.",
        "By Hand\nCuts only the boxes that you draw."};
    SUI::AlignToFields();
    (void)SUI::Segmented("SpriteEditor.Cut", Cuts, Data.Cut, CutTips);
    SUI::SameLine();
    if (Data.Cut == static_cast<int32>(ESpriteCut::Hand))
    {
        SUI::AlignToFields();
        SUI::Text("Drag on the picture", EUITone::Faint);
    }
    else
    {
        if (SUI::Button("Slice Picture", EUIButton::Primary))
        {
            SMenuList::Notify(FSpriteEditor::CutPicture(Data, Editor));
        }
        SUI::Tooltip("Splits the picture into pieces by the grid or by shape.");
    }
    SUI::SameLine();
    if (Data.Cut == static_cast<int32>(ESpriteCut::Grid))
    {
        (void)SUI::Checkbox("Cells", Data.bShowGrid);
        SUI::Tooltip("Shows the cells that the grid cuts");
        SUI::SameLine();
    }
    (void)SUI::Checkbox("Pivots", Data.bShowPivots);
    SUI::Tooltip("Marks the point of each piece that sits on the entity");
    SUI::SameLine();
    SUI::TextInFont(FString::Format("{:.0f} \xC3\x97 {:.0f} px", PictureSize.X, PictureSize.Y), EUIFont::Small, EUITone::Faint);
}

void SSpriteEditor::DrawPicture(const MTexture& Picture)
{
    const SUICanvas Canvas("SpriteEditor.Canvas", SUI::GetAvailableSize());
    const FVector2 Room = Canvas.GetSize();
    const FVector2 Pixels = Picture.GetSize();
    const float Margin = SUI::Scaled(PictureMargin) * 2.0f;
    if (Data.bFit)
    {
        Data.View.Center = Pixels * 0.5f;
        Data.View.Zoom = FMath::Max(0.01f, FMath::Min((Room.X - Margin) / Pixels.X, (Room.Y - Margin) / Pixels.Y));
    }
    const float Scale = Data.View.Zoom;
    const FVector2 Start = Data.View.ToCanvas(FVector2(), Room);
    const FVector2 Corner = FVector2(FMath::Round(Start.X), FMath::Round(Start.Y));
    SPictures::DrawChecker(Canvas, Corner, Corner + Pixels * Scale);
    Canvas.SetSharpPixels(Picture.HasSharpPixels());
    Canvas.Image(Picture.GetUITextureId(), Corner, Corner + Pixels * Scale);
    Canvas.SetSharpPixels(false);
    DrawPieces(Canvas, Corner, Scale);
    HandleMouse(Canvas, Corner, Scale, Pixels);
}

void SSpriteEditor::DrawPieces(const SUICanvas& Canvas, FVector2 Corner, float Scale) const
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    if (Data.Cut == static_cast<int32>(ESpriteCut::Grid) && Data.bShowGrid)
    {
        if (Data.bFindCells)
        {
            FSpriteEditor::FindCells(Data, Editor);
        }
        for (const FSpritePiece& Cell : Data.Cells)
        {
            Canvas.StrokeRect(Corner + Cell.Position * Scale, Corner + (Cell.Position + Cell.Size) * Scale, Colors.TextFaint);
        }
    }
    for (int32 Index = 0; Index < Data.Sheet.Pieces.Num(); ++Index)
    {
        const FSpritePiece& Piece = Data.Sheet.Pieces[Index];
        const FVector2 Min = Corner + Piece.Position * Scale;
        const FVector2 Max = Min + Piece.Size * Scale;
        const bool bChosen = Data.Selected.Contains(Index);
        if (bChosen)
        {
            Canvas.FillRect(Min, Max, Colors.Accent.WithAlpha(40));
        }
        Canvas.StrokeRect(Min, Max, bChosen ? Colors.Accent : Colors.Ok, bChosen ? SUI::Scaled(2.0f) : 1.0f);
        if (Data.bShowPivots)
        {
            const FVector2 Pivot = FVector2(FMath::Lerp(Min.X, Max.X, Piece.Pivot.X), FMath::Lerp(Min.Y, Max.Y, Piece.Pivot.Y));
            Canvas.FillCircle(Pivot, SUI::Scaled(3.5f), Colors.Base);
            Canvas.FillCircle(Pivot, SUI::Scaled(2.5f), Colors.Warning);
        }
    }
    if (const FSpritePiece* const Chosen = FSpriteEditor::FindChosen(Data))
    {
        const FVector2 Handle = Corner + (Chosen->Position + Chosen->Size) * Scale;
        const FVector2 Half = FVector2(SUI::Scaled(HandleHalf), SUI::Scaled(HandleHalf));
        Canvas.FillRect(Handle - Half, Handle + Half, Colors.Accent);
    }
}

void SSpriteEditor::HandleMouse(const SUICanvas& Canvas, FVector2 Corner, float Scale, FVector2 PictureSize)
{
    const FVector2 Mouse = Canvas.GetMousePosition();
    const FVector2 Pixel = (Mouse - Corner) * (1.0f / Scale);
    if (const float Wheel = Canvas.GetWheel(); Wheel != 0.0f)
    {
        Data.View.ZoomAt(Mouse, Canvas.GetSize(), FMath::Clamp(Scale * FMath::Pow(WheelZoom, Wheel), 0.05f, MaxZoom));
        Data.bFit = false;
    }
    if (Canvas.IsDragging(EUIMouseButton::Middle))
    {
        Data.View.Pan(Canvas.GetMouseDelta());
        Data.bFit = false;
    }
    if (Canvas.IsHovered())
    {
        SUI::HoldShortcut("F");
        Data.bFit |= SUI::IsShortcutPressed("F");
    }
    const int32 Under = FSpriteEditor::FindAt(Data, Pixel);
    if (Canvas.WasRightClicked())
    {
        if (!Data.Selected.Contains(Under))
        {
            FSpriteEditor::Pick(Data, Under, false);
        }
        bOpenMenu = !Data.Selected.IsEmpty();
    }
    if (Data.Press.IsSet())
    {
        RunPress(*Data.Press, Scale);
        Data.Press.Reset();
    }
    if (Canvas.WasClicked())
    {
        FSpritePress Press;
        Press.Pixel = Pixel;
        Press.bCtrl = SUI::IsCtrlDown();
        Press.bShift = SUI::IsShiftDown();
        Data.Press = Press;
    }
    if (Data.Drag == ESpriteDrag::None)
    {
        return;
    }
    if (Canvas.IsDragging(EUIMouseButton::Left))
    {
        FSpriteEditor::DragTo(Data, Pixel, PictureSize);
    }
    else
    {
        FSpriteEditor::EndDrag(Data);
    }
}

void SSpriteEditor::RunPress(const FSpritePress& Press, float Scale)
{
    const FSpritePiece* const Chosen = FSpriteEditor::FindChosen(Data);
    const FVector2 Handle = Chosen != nullptr ? Chosen->Position + Chosen->Size : FVector2();
    const float Reach = SUI::Scaled(HandleHalf * 1.5f) / Scale;
    const bool bHand = Data.Cut == static_cast<int32>(ESpriteCut::Hand);
    const int32 Under = FSpriteEditor::FindAt(Data, Press.Pixel);
    if (Chosen != nullptr && FMath::Abs(Press.Pixel.X - Handle.X) <= Reach && FMath::Abs(Press.Pixel.Y - Handle.Y) <= Reach)
    {
        FSpriteEditor::StartDrag(Data, Editor, ESpriteDrag::Resize, Press.Pixel);
    }
    else if (Under == IndexNone && bHand)
    {
        FSpriteEditor::StartDrag(Data, Editor, ESpriteDrag::Draw, Press.Pixel);
    }
    else
    {
        // A drag moves the piece that shows its fields, so only when that is the one under the mouse
        PickByMouse(Under, Press.bCtrl, Press.bShift);
        const bool bMoves = bHand && !Data.Selected.IsEmpty() && Data.Selected.Last() == Under;
        FSpriteEditor::StartDrag(Data, Editor, bMoves ? ESpriteDrag::Move : ESpriteDrag::None, Press.Pixel);
    }
}

void SSpriteEditor::PickByMouse(int32 Index, bool bCtrl, bool bShift)
{
    if (bShift && Index != IndexNone)
    {
        FSpriteEditor::PickTo(Data, Index);
        return;
    }
    FSpriteEditor::Pick(Data, Index, bCtrl);
}

void SSpriteEditor::DrawTable(FVector2 Size)
{
    SUI::BeginRegion("SpriteEditor.Table", Size, true);
    const int32 Chosen = Data.Selected.Num();
    SUI::AlignToFields();
    SUI::TextInFont("Pieces", EUIFont::Strong);
    SUI::SameLine();
    SUI::Text(Data.Sheet.Pieces.IsEmpty() ? FString("none yet") : FString::Format("{}, {} chosen", Data.Sheet.Pieces.Num(), Chosen), EUITone::Faint);
    if (Chosen == 0 && !Data.Sheet.Pieces.IsEmpty())
    {
        DrawSheetButtons();
    }
    if (Chosen > 0)
    {
        const FString Flipbook = Chosen == 1 ? FString("Create Flipbook") : FString::Format("Create Flipbook of {}", Chosen);
        SUI::SameLine();
        SUI::AlignRight(SUI::GetButtonWidth("Place in Scene") + SUI::GetItemSpacing().X + SUI::GetButtonWidth(Flipbook, EUIIcon::Film));
        if (SUI::Button("Place in Scene", EUIButton::Secondary))
        {
            FSpriteEditor::PlaceInScene(Data, Editor);
        }
        SUI::Tooltip("Adds a sprite of each chosen piece in the middle of the view");
        SUI::SameLine();
        if (SUI::Button(Flipbook, EUIButton::Secondary, EUIIcon::Film))
        {
            SMenuList::Notify(FSpriteEditor::MakeFlipbook(Data, Editor));
        }
        SUI::Tooltip("Makes a flipbook that shows the chosen pieces in turn");
    }
    if (Data.Sheet.Pieces.IsEmpty())
    {
        SUI::TextWrapped("Choose the size of a cell on the right and click Slice Picture, or let Auto find each thing that is drawn.", EUITone::Faint);
        SUI::EndRegion();
        return;
    }
    const TArray<FPropertyTableRow> Rows = FSpriteEditor::GetRows(Data);
    FPropertyGridContext Context;
    Context.HiddenProperties = {"Name"};
    const FPropertyTableEvent Event = SPropertyTable::Draw("SpriteEditor.Pieces", Rows, Context, SUI::GetAvailableSize().Y);
    Data.bChanged |= Event.Changed != IndexNone;
    if (Event.Picked != IndexNone)
    {
        PickByMouse(Event.Picked, SUI::IsCtrlDown(), SUI::IsShiftDown());
    }
    if (Event.Menu != IndexNone)
    {
        if (!Data.Selected.Contains(Event.Menu))
        {
            FSpriteEditor::Pick(Data, Event.Menu, false);
        }
        bOpenMenu = true;
    }
    SUI::EndRegion();
}

void SSpriteEditor::DrawSheetButtons()
{
    TArray<FMenuItem> Items;
    FMenus::AddExtensions(Items, Editor, FEditorMenus::SpriteSheet.GetText(), MCommandArguments().SetArgument("asset", Data.Asset.ToString()));
    for (const FMenuItem& Item : Items)
    {
        if (Item.Type != EMenuItemType::Command)
        {
            continue;
        }
        SUI::SameLine();
        const SUIDisabledScope Disabled(!Item.bEnabled);
        if (SUI::Button(Item.Label))
        {
            SMenuList::Notify(FMenus::Run(Editor, Item));
        }
        SUI::Tooltip(Item.Tooltip);
    }
}

void SSpriteEditor::DrawPivots()
{
    const FSpritePiece* const Chosen = FSpriteEditor::FindChosen(Data);
    if (Chosen == nullptr)
    {
        return;
    }
    int32 Now = IndexNone;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        Now = Chosen->Pivot == Pivots[Index] ? Index : Now;
    }
    SUI::Indent(24.0f);
    if (SUI::Segmented("SpriteEditor.Pivot", PivotNames, Now, PivotTips))
    {
        FSpriteEditor::SetPivot(Data, Pivots[Now]);
    }
    SUI::Unindent(24.0f);
}

void SSpriteEditor::RunActions()
{
    if (bOpenMenu)
    {
        SUI::OpenPopupMenu(MenuId);
    }
    bool bDelete = false;
    if (SUI::BeginPopupMenu(MenuId))
    {
        if (SUI::MenuItem("Create Flipbook"))
        {
            SMenuList::Notify(FSpriteEditor::MakeFlipbook(Data, Editor));
        }
        if (SUI::MenuItem("Place in Scene"))
        {
            FSpriteEditor::PlaceInScene(Data, Editor);
        }
        bDelete = SUI::ToneMenuItem("Delete", "Del", EUITone::Error);
        SUI::EndPopupMenu();
    }
    if (SUI::IsPanelFocused() && !Data.Sheet.Pieces.IsEmpty())
    {
        SUI::HoldShortcut("Ctrl A");
        if (SUI::IsShortcutPressed("Ctrl A"))
        {
            Data.Selected.Clear();
            FSpriteEditor::PickTo(Data, 0);
            FSpriteEditor::PickTo(Data, Data.Sheet.Pieces.Num() - 1);
        }
        SUI::HoldShortcut("Del");
        bDelete |= SUI::IsShortcutPressed("Del");
    }
    if (bDelete)
    {
        FSpriteEditor::Delete(Data);
    }
}
