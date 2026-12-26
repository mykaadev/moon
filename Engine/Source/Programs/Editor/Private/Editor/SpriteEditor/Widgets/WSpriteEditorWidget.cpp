#include "Editor/SpriteEditor/Widgets/WSpriteEditorWidget.h"

#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/SpriteEditor/Libraries/LSpriteEditorLibrary.h"
#include "Editor/SpriteEditor/Types/FSpriteEditorData.h"
#include "Editor/Thumbnails/Libraries/LAssetThumbnailsLibrary.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Pictures/Widgets/WPicturesWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "EditorFramework/Properties/Widgets/WPropertyTableWidget.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"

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

WSpriteEditorWidget::WSpriteEditorWidget(MEditor& InEditor, FSpriteEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void WSpriteEditorWidget::Draw(FVector2 Size)
{
    const TSharedPtr<ATextureAsset> Picture = LAssetThumbnailsLibrary::FindPicture(Editor, Data.Asset);
    if (!Picture.IsValid())
    {
        LUILibrary::BeginRegion("SpriteEditor.Problem", Size);
        LUILibrary::TextWrapped("The picture cannot be read. The Output Log says why.", EUITone::Error);
        LUILibrary::EndRegion();
        return;
    }
    const float Top = LMathLibrary::Round(Size.Y * PictureShare);
    LUILibrary::BeginGroup();
    LUILibrary::BeginRegion("SpriteEditor.Picture", FVector2(Size.X, Top), true);
    DrawBar(Picture->GetSize());
    DrawPicture(*Picture);
    LUILibrary::EndRegion();
    DrawTable(FVector2(Size.X, LUILibrary::GetAvailableSize().Y));
    LUILibrary::EndGroup();
    RunActions();
}

void WSpriteEditorWidget::DrawBar(FVector2 PictureSize)
{
    static constexpr FStringView Cuts[] = {"Grid", "Auto", "By Hand"};
    static constexpr FStringView CutTips[] = {"Grid\nCuts the picture into equal cells.", "Auto\nPuts a box around each thing that is drawn.",
        "By Hand\nCuts only the boxes that you draw."};
    LUILibrary::AlignToFields();
    (void)LUILibrary::Segmented("SpriteEditor.Cut", Cuts, Data.Cut, CutTips);
    LUILibrary::SameLine();
    if (Data.Cut == static_cast<int32>(ESpriteCut::Hand))
    {
        LUILibrary::AlignToFields();
        LUILibrary::Text("Drag on the picture", EUITone::Faint);
    }
    else
    {
        if (LUILibrary::Button("Slice Picture", EUIButton::Primary))
        {
            WMenuListWidget::Notify(LSpriteEditorLibrary::CutPicture(Data, Editor));
        }
        LUILibrary::Tooltip("Splits the picture into pieces by the grid or by shape.");
    }
    LUILibrary::SameLine();
    if (Data.Cut == static_cast<int32>(ESpriteCut::Grid))
    {
        (void)LUILibrary::Checkbox("Cells", Data.bShowGrid);
        LUILibrary::Tooltip("Shows the cells that the grid cuts");
        LUILibrary::SameLine();
    }
    (void)LUILibrary::Checkbox("Pivots", Data.bShowPivots);
    LUILibrary::Tooltip("Marks the point of each piece that sits on the entity");
    LUILibrary::SameLine();
    LUILibrary::TextInFont(FString::Format("{:.0f} \xC3\x97 {:.0f} px", PictureSize.X, PictureSize.Y), EUIFont::Small, EUITone::Faint);
}

void WSpriteEditorWidget::DrawPicture(const ATextureAsset& Picture)
{
    const WUICanvasWidget Canvas("SpriteEditor.Canvas", LUILibrary::GetAvailableSize());
    const FVector2 Room = Canvas.GetSize();
    const FVector2 Pixels = Picture.GetSize();
    const float Margin = LUILibrary::Scaled(PictureMargin) * 2.0f;
    if (Data.bFit)
    {
        Data.View.Center = Pixels * 0.5f;
        Data.View.Zoom = LMathLibrary::Max(0.01f, LMathLibrary::Min((Room.X - Margin) / Pixels.X, (Room.Y - Margin) / Pixels.Y));
    }
    const float Scale = Data.View.Zoom;
    const FVector2 Start = Data.View.ToCanvas(FVector2(), Room);
    const FVector2 Corner = FVector2(LMathLibrary::Round(Start.X), LMathLibrary::Round(Start.Y));
    WPicturesWidget::DrawChecker(Canvas, Corner, Corner + Pixels * Scale);
    Canvas.SetSharpPixels(Picture.HasSharpPixels());
    Canvas.Image(Picture.GetUITextureId(), Corner, Corner + Pixels * Scale);
    Canvas.SetSharpPixels(false);
    DrawPieces(Canvas, Corner, Scale);
    HandleMouse(Canvas, Corner, Scale, Pixels);
}

void WSpriteEditorWidget::DrawPieces(const WUICanvasWidget& Canvas, FVector2 Corner, float Scale) const
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    if (Data.Cut == static_cast<int32>(ESpriteCut::Grid) && Data.bShowGrid)
    {
        if (Data.bFindCells)
        {
            LSpriteEditorLibrary::FindCells(Data, Editor);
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
        Canvas.StrokeRect(Min, Max, bChosen ? Colors.Accent : Colors.Ok, bChosen ? LUILibrary::Scaled(2.0f) : 1.0f);
        if (Data.bShowPivots)
        {
            const FVector2 Pivot = FVector2(LMathLibrary::Lerp(Min.X, Max.X, Piece.Pivot.X), LMathLibrary::Lerp(Min.Y, Max.Y, Piece.Pivot.Y));
            Canvas.FillCircle(Pivot, LUILibrary::Scaled(3.5f), Colors.Base);
            Canvas.FillCircle(Pivot, LUILibrary::Scaled(2.5f), Colors.Warning);
        }
    }
    if (const FSpritePiece* const Chosen = LSpriteEditorLibrary::FindChosen(Data))
    {
        const FVector2 Handle = Corner + (Chosen->Position + Chosen->Size) * Scale;
        const FVector2 Half = FVector2(LUILibrary::Scaled(HandleHalf), LUILibrary::Scaled(HandleHalf));
        Canvas.FillRect(Handle - Half, Handle + Half, Colors.Accent);
    }
}

void WSpriteEditorWidget::HandleMouse(const WUICanvasWidget& Canvas, FVector2 Corner, float Scale, FVector2 PictureSize)
{
    const FVector2 Mouse = Canvas.GetMousePosition();
    const FVector2 Pixel = (Mouse - Corner) * (1.0f / Scale);
    if (const float Wheel = Canvas.GetWheel(); Wheel != 0.0f)
    {
        Data.View.ZoomAt(Mouse, Canvas.GetSize(), LMathLibrary::Clamp(Scale * LMathLibrary::Pow(WheelZoom, Wheel), 0.05f, MaxZoom));
        Data.bFit = false;
    }
    if (Canvas.IsDragging(EUIMouseButton::Middle))
    {
        Data.View.Pan(Canvas.GetMouseDelta());
        Data.bFit = false;
    }
    if (Canvas.IsHovered())
    {
        LUILibrary::HoldShortcut("F");
        Data.bFit |= LUILibrary::IsShortcutPressed("F");
    }
    const int32 Under = LSpriteEditorLibrary::FindAt(Data, Pixel);
    if (Canvas.WasRightClicked())
    {
        if (!Data.Selected.Contains(Under))
        {
            LSpriteEditorLibrary::Pick(Data, Under, false);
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
        Press.bCtrl = LUILibrary::IsCtrlDown();
        Press.bShift = LUILibrary::IsShiftDown();
        Data.Press = Press;
    }
    if (Data.Drag == ESpriteDrag::None)
    {
        return;
    }
    if (Canvas.IsDragging(EUIMouseButton::Left))
    {
        LSpriteEditorLibrary::DragTo(Data, Pixel, PictureSize);
    }
    else
    {
        LSpriteEditorLibrary::EndDrag(Data);
    }
}

void WSpriteEditorWidget::RunPress(const FSpritePress& Press, float Scale)
{
    const FSpritePiece* const Chosen = LSpriteEditorLibrary::FindChosen(Data);
    const FVector2 Handle = Chosen != nullptr ? Chosen->Position + Chosen->Size : FVector2();
    const float Reach = LUILibrary::Scaled(HandleHalf * 1.5f) / Scale;
    const bool bHand = Data.Cut == static_cast<int32>(ESpriteCut::Hand);
    const int32 Under = LSpriteEditorLibrary::FindAt(Data, Press.Pixel);
    if (Chosen != nullptr && LMathLibrary::Abs(Press.Pixel.X - Handle.X) <= Reach && LMathLibrary::Abs(Press.Pixel.Y - Handle.Y) <= Reach)
    {
        LSpriteEditorLibrary::StartDrag(Data, Editor, ESpriteDrag::Resize, Press.Pixel);
    }
    else if (Under == IndexNone && bHand)
    {
        LSpriteEditorLibrary::StartDrag(Data, Editor, ESpriteDrag::Draw, Press.Pixel);
    }
    else
    {
        // A drag moves the piece that shows its fields, so only when that is the one under the mouse
        PickByMouse(Under, Press.bCtrl, Press.bShift);
        const bool bMoves = bHand && !Data.Selected.IsEmpty() && Data.Selected.Last() == Under;
        LSpriteEditorLibrary::StartDrag(Data, Editor, bMoves ? ESpriteDrag::Move : ESpriteDrag::None, Press.Pixel);
    }
}

void WSpriteEditorWidget::PickByMouse(int32 Index, bool bCtrl, bool bShift)
{
    if (bShift && Index != IndexNone)
    {
        LSpriteEditorLibrary::PickTo(Data, Index);
        return;
    }
    LSpriteEditorLibrary::Pick(Data, Index, bCtrl);
}

void WSpriteEditorWidget::DrawTable(FVector2 Size)
{
    LUILibrary::BeginRegion("SpriteEditor.Table", Size, true);
    const int32 Chosen = Data.Selected.Num();
    LUILibrary::AlignToFields();
    LUILibrary::TextInFont("Pieces", EUIFont::Strong);
    LUILibrary::SameLine();
    LUILibrary::Text(Data.Sheet.Pieces.IsEmpty() ? FString("none yet") : FString::Format("{}, {} chosen", Data.Sheet.Pieces.Num(), Chosen), EUITone::Faint);
    if (Chosen == 0 && !Data.Sheet.Pieces.IsEmpty())
    {
        DrawSheetButtons();
    }
    if (Chosen > 0)
    {
        const FString Flipbook = Chosen == 1 ? FString("Create Flipbook") : FString::Format("Create Flipbook of {}", Chosen);
        LUILibrary::SameLine();
        LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Place in Scene") + LUILibrary::GetItemSpacing().X + LUILibrary::GetButtonWidth(Flipbook, EUIIcon::Film));
        if (LUILibrary::Button("Place in Scene", EUIButton::Secondary))
        {
            LSpriteEditorLibrary::PlaceInScene(Data, Editor);
        }
        LUILibrary::Tooltip("Adds a sprite of each chosen piece in the middle of the view");
        LUILibrary::SameLine();
        if (LUILibrary::Button(Flipbook, EUIButton::Secondary, EUIIcon::Film))
        {
            WMenuListWidget::Notify(LSpriteEditorLibrary::MakeFlipbook(Data, Editor));
        }
        LUILibrary::Tooltip("Makes a flipbook that shows the chosen pieces in turn");
    }
    if (Data.Sheet.Pieces.IsEmpty())
    {
        LUILibrary::TextWrapped("Choose the size of a cell on the right and click Slice Picture, or let Auto find each thing that is drawn.", EUITone::Faint);
        LUILibrary::EndRegion();
        return;
    }
    const TArray<FPropertyTableRow> Rows = LSpriteEditorLibrary::GetRows(Data);
    FPropertyGridContext Context;
    Context.HiddenProperties = {"Name"};
    const FPropertyTableEvent Event = WPropertyTableWidget::Draw("SpriteEditor.Pieces", Rows, Context, LUILibrary::GetAvailableSize().Y);
    Data.bChanged |= Event.Changed != IndexNone;
    if (Event.Picked != IndexNone)
    {
        PickByMouse(Event.Picked, LUILibrary::IsCtrlDown(), LUILibrary::IsShiftDown());
    }
    if (Event.Menu != IndexNone)
    {
        if (!Data.Selected.Contains(Event.Menu))
        {
            LSpriteEditorLibrary::Pick(Data, Event.Menu, false);
        }
        bOpenMenu = true;
    }
    LUILibrary::EndRegion();
}

void WSpriteEditorWidget::DrawSheetButtons()
{
    TArray<FMenuItem> Items;
    LMenusLibrary::AddExtensions(Items, Editor, FEditorMenus::SpriteSheet.GetText(), FCommandArguments().SetArgument("asset", Data.Asset.ToString()));
    for (const FMenuItem& Item : Items)
    {
        if (Item.Type != EMenuItemType::Command)
        {
            continue;
        }
        LUILibrary::SameLine();
        const MUIDisabledScope Disabled(!Item.bEnabled);
        if (LUILibrary::Button(Item.Label))
        {
            WMenuListWidget::Notify(LMenusLibrary::Run(Editor, Item));
        }
        LUILibrary::Tooltip(Item.Tooltip);
    }
}

void WSpriteEditorWidget::DrawPivots()
{
    const FSpritePiece* const Chosen = LSpriteEditorLibrary::FindChosen(Data);
    if (Chosen == nullptr)
    {
        return;
    }
    int32 Now = IndexNone;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        Now = Chosen->Pivot == Pivots[Index] ? Index : Now;
    }
    LUILibrary::Indent(24.0f);
    if (LUILibrary::Segmented("SpriteEditor.Pivot", PivotNames, Now, PivotTips))
    {
        LSpriteEditorLibrary::SetPivot(Data, Pivots[Now]);
    }
    LUILibrary::Unindent(24.0f);
}

void WSpriteEditorWidget::RunActions()
{
    if (bOpenMenu)
    {
        LUILibrary::OpenPopupMenu(MenuId);
    }
    bool bDelete = false;
    if (LUILibrary::BeginPopupMenu(MenuId))
    {
        if (LUILibrary::MenuItem("Create Flipbook"))
        {
            WMenuListWidget::Notify(LSpriteEditorLibrary::MakeFlipbook(Data, Editor));
        }
        if (LUILibrary::MenuItem("Place in Scene"))
        {
            LSpriteEditorLibrary::PlaceInScene(Data, Editor);
        }
        bDelete = LUILibrary::ToneMenuItem("Delete", "Del", EUITone::Error);
        LUILibrary::EndPopupMenu();
    }
    if (LUILibrary::IsPanelFocused() && !Data.Sheet.Pieces.IsEmpty())
    {
        LUILibrary::HoldShortcut("Ctrl A");
        if (LUILibrary::IsShortcutPressed("Ctrl A"))
        {
            Data.Selected.Clear();
            LSpriteEditorLibrary::PickTo(Data, 0);
            LSpriteEditorLibrary::PickTo(Data, Data.Sheet.Pieces.Num() - 1);
        }
        LUILibrary::HoldShortcut("Del");
        bDelete |= LUILibrary::IsShortcutPressed("Del");
    }
    if (bDelete)
    {
        LSpriteEditorLibrary::Delete(Data);
    }
}
