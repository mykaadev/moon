#include "Editor/WidgetEditor/Widgets/WWidgetEditorWidget.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/WidgetEditor/Libraries/LWidgetEditorLibrary.h"
#include "Editor/WidgetEditor/Types/FWidgetEditorData.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "GameUI/Libraries/LWidgetTreesLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Types/FUIValueField.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The menus that add a widget and that act on one
static constexpr FStringView AddMenuId = "WidgetEditor.Add";
static constexpr FStringView WidgetMenuId = "WidgetEditor.Widget";

// What a drag of a widget in the list carries
static constexpr FStringView WidgetDrag = "Moon.Widget";

// The list's width in UI pixels, and its share of the height; the values to show get the rest
static constexpr float ListWidth = 236.0f;
static constexpr float ListShare = 0.6f;

// The room around the picture, and half the side of the handle, in UI pixels
static constexpr float PictureMargin = 12.0f;
static constexpr float HandleHalf = 4.0f;

// The share of each side that an old display may cut off
static constexpr float SafeShare = 0.05f;

WWidgetEditorWidget::WWidgetEditorWidget(MEditor& InEditor, FWidgetEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void WWidgetEditorWidget::Draw(FVector2 Size)
{
    const float Left = LMathLibrary::Round(LMathLibrary::Min(LUILibrary::Scaled(ListWidth), Size.X * 0.4f));
    const float Top = LMathLibrary::Round(Size.Y * ListShare);
    LUILibrary::BeginGroup();
    DrawList(FVector2(Left, Top));
    DrawPreviewValues(FVector2(Left, LUILibrary::GetAvailableSize().Y));
    LUILibrary::EndGroup();
    LUILibrary::SameLine(0.0f);
    DrawScreen(FVector2(Size.X - Left, Size.Y));
    DrawMenus();
    RunKeys();
}

void WWidgetEditorWidget::DrawList(FVector2 Size)
{
    LUILibrary::BeginRegion("WidgetEditor.List", Size, true);
    LUILibrary::TextInFont("Widgets", EUIFont::Strong);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Add Widget", EUIIcon::Plus));
    if (LUILibrary::Button("Add Widget", EUIButton::Ghost, EUIIcon::Plus))
    {
        OpenMenu = AddMenuId;
    }
    LUILibrary::Tooltip("Adds a widget, inside the chosen panel or list");
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Name"), FUIColumn::Fixed("Type", 76.0f)};
    const int32 Count = Data.Screen->GetTree().Nodes.Num();
    if (Count == 0)
    {
        LUILibrary::TextWrapped("The screen is empty. Add a text, a bar or a button.", EUITone::Faint);
    }
    else if (LUILibrary::BeginTable("WidgetEditor.Rows", Columns, 0.0f, false))
    {
        // A drop changes the tree, and the rows follow in the next frame
        for (int32 Index = 0; Index < Count && Index < Data.Screen->GetTree().Nodes.Num(); ++Index)
        {
            DrawRow(Index);
        }
        LUILibrary::EndTable();
    }
    LUILibrary::EndRegion();
}

void WWidgetEditorWidget::DrawRow(int32 Index)
{
    const FWidgetNode& Node = Data.Screen->GetTree().Nodes[Index];
    const FString Type = Node.What.IsSet() ? Node.What.GetStruct()->DisplayName : FString("Unknown");
    const float Indent = static_cast<float>(LWidgetTreesLibrary::GetDepth(Data.Screen->GetTree(), Index)) * 14.0f;
    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    if (LUILibrary::SelectableRow(FString::Format("Widget.{}", Index), Index == Data.Selected))
    {
        Data.Selected = Index;
    }
    if (LUILibrary::WasRightClicked())
    {
        Data.Selected = Index;
        OpenMenu = WidgetMenuId;
    }
    LUILibrary::Tooltip(FString::Format("{}\nClick to select. Drag onto another widget to put it inside. Right-click for more.", Node.Name));
    if (LUILibrary::BeginDragSource(WidgetDrag, FString::Format("{}", Index)))
    {
        LUILibrary::Text(Node.Name);
        LUILibrary::EndDragSource();
    }
    const FUIDrop Drop = LUILibrary::GetDrop(WidgetDrag);
    LUILibrary::IndentGuides(static_cast<int32>(Indent / 14.0f), 14.0f);
    LUILibrary::Indent(Indent);
    LUILibrary::Icon(Node.What.IsSet() ? Node.What.Get()->GetIcon() : FUIIcon(EUIIcon::TriangleAlert), EUITone::Muted);
    LUILibrary::SameLine(6.0f);
    LUILibrary::Text(Node.Name);
    LUILibrary::Unindent(Indent);
    LUILibrary::TableColumn();
    LUILibrary::TextClipped(Type, LUILibrary::GetAvailableSize().X, EUITone::Faint);
    if (const TOptional<int32> Dropped = Drop.bDropped ? FString(Drop.Payload).ToInt32() : TOptional<int32>())
    {
        LWidgetEditorLibrary::PutIn(Data, Editor, *Dropped, Index);
    }
}

void WWidgetEditorWidget::DrawPreviewValues(FVector2 Size)
{
    LUILibrary::BeginRegion("WidgetEditor.Values", Size, true);
    LUILibrary::TextInFont("Preview Values", EUIFont::Strong);
    LUILibrary::Tooltip("Only for this picture. In the game, the code and the components give them");
    if (Data.Names.IsEmpty())
    {
        LUILibrary::TextWrapped("No widget needs a value yet. Write {Score} in a text to show one.", EUITone::Faint);
    }
    else if (LUILibrary::BeginProperties("WidgetEditor.Names"))
    {
        for (const FWidgetPreviewView& Name : Data.Names)
        {
            DrawPreviewValue(Name);
        }
        LUILibrary::EndProperties();
    }
    LUILibrary::EndRegion();
}

void WWidgetEditorWidget::DrawPreviewValue(const FWidgetPreviewView& Name)
{
    const FString& Text = Name.Binding.Name;
    const FString Id = FString::Format("##Preview.{}.{}", static_cast<int32>(Name.Binding.Type), Text);
    LUILibrary::Property(Text);
    LUILibrary::Tooltip(Name.Source);
    if (Name.bWrong)
    {
        LUILibrary::Icon(EUIIcon::TriangleAlert, EUITone::Warning);
        LUILibrary::Tooltip(Name.Source);
        LUILibrary::SameLine();
    }
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
    switch (Name.Binding.Type)
    {
    case EWidgetBinding::Text:
        (void)LUILibrary::TextField(Id, *Data.Preview.Texts.Find(Text));
        break;
    case EWidgetBinding::Number:
        (void)LUILibrary::SliderFloat(Id, *Data.Preview.Numbers.Find(Text), 0.0f, 1.0f);
        break;
    case EWidgetBinding::Flag:
        (void)LUILibrary::Checkbox(Id, *Data.Preview.Flags.Find(Text));
        LUILibrary::Tooltip(FString::Format("{}\nTurns this value on or off in the preview only.", Text));
        break;
    case EWidgetBinding::Color:
    {
        const FColor* const Given = Data.Preview.Colors.Find(Text);
        FColor Color = Given != nullptr ? *Given : FColor::White();
        if (LUILibrary::ColorHexField(Id, Color))
        {
            Data.Preview.Colors.Add(Text, Color);
        }
        break;
    }
    case EWidgetBinding::List:
    {
        TArray<FWidgetBindings>& Items = Data.Preview.Lists.FindOrAdd(Text);
        float Count = static_cast<float>(Items.Num());
        if (LUILibrary::SliderFloat(Id, Count, 0.0f, 20.0f, 0))
        {
            Items.SetNum(LMathLibrary::RoundToInt(Count));
        }
        LUILibrary::Tooltip("How many items the list has in the preview only.");
        break;
    }
    case EWidgetBinding::Image:
        LUILibrary::Text("the image of the widget", EUITone::Faint);
        break;
    case EWidgetBinding::Point:
        LUILibrary::Text("the middle", EUITone::Faint);
        break;
    }
}

void WWidgetEditorWidget::DrawScreen(FVector2 Size)
{
    LUILibrary::BeginRegion("WidgetEditor.Screen", Size, true);
    TArray<FStringView> Names;
    TArray<FStringView> Summaries;
    for (const FWidgetResolution& Resolution : LWidgetEditorLibrary::GetResolutions())
    {
        Names.Add(Resolution.Name);
        Summaries.Add(Resolution.Summary);
    }
    LUILibrary::AlignToFields();
    LUILibrary::Text("Preview at", EUITone::Muted);
    LUILibrary::SameLine();
    (void)LUILibrary::Segmented("WidgetEditor.Size", Names, Data.Resolution, Summaries);
    LUILibrary::SameLine();
    (void)LUILibrary::Checkbox("Safe Area", Data.bSafeArea);
    LUILibrary::Tooltip("Outlines the part that every display shows");

    const FVector2 Resolution = LWidgetEditorLibrary::GetResolutions()[Data.Resolution].Size;
    LUILibrary::SameLine();
    LUILibrary::TextInFont(FString::Format("{:.0f} \xC3\x97 {:.0f}", Resolution.X, Resolution.Y), EUIFont::Small, EUITone::Faint);
    DrawPicture(Resolution);
    LUILibrary::EndRegion();
}

void WWidgetEditorWidget::DrawPicture(FVector2 Resolution)
{
    const FVector2 Room = LUILibrary::GetAvailableSize();
    const WUICanvasWidget Canvas("WidgetEditor.Canvas", Room);
    const float Margin = LUILibrary::Scaled(PictureMargin);
    const float Fit = LMathLibrary::Max(0.01f, LMathLibrary::Min((Room.X - Margin * 2.0f) / Resolution.X, (Room.Y - Margin * 2.0f) / Resolution.Y));
    const FVector2 Picture = FVector2(LMathLibrary::Floor(Resolution.X * Fit), LMathLibrary::Floor(Resolution.Y * Fit));
    const FVector2 Corner = FVector2(LMathLibrary::Floor((Room.X - Picture.X) * 0.5f), LMathLibrary::Floor((Room.Y - Picture.Y) * 0.5f));
    for (const FWidgetPreviewView& Name : Data.Names)
    {
        if (Name.Binding.Type == EWidgetBinding::Point)
        {
            Data.Preview.Points.Add(Name.Binding.Name, Picture * 0.5f);
        }
    }
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    Data.PictureScale = Data.Screen->GetScale(Picture.Y);
    {
        const WUICanvasWidget Shown(Canvas.GetOrigin() + Corner, Picture, EUICanvasLayer::CurrentPanel);
        Shown.FillRect(FVector2::Zero(), Picture, Colors.Base);
        Data.Screen->DrawPreview(Shown, Data.Preview);
        if (Data.bSafeArea)
        {
            const float Inset = Picture.Y * SafeShare;
            Shown.StrokeRect(FVector2(Inset, Inset), Picture - FVector2(Inset, Inset), Colors.Line);
        }
        DrawSelection(Shown);
    }
    Canvas.StrokeRect(Corner, Corner + Picture, Colors.Line);
    HandleMouse(Canvas, Corner);
}

void WWidgetEditorWidget::DrawSelection(const WUICanvasWidget& Picture) const
{
    const TArray<FWidgetNode>& Nodes = Data.Screen->GetTree().Nodes;
    const FWidgetPlace* const Place = LWidgetEditorLibrary::FindSelectedPlace(Data);
    if (!Nodes.IsValidIndex(Data.Selected) || Place == nullptr)
    {
        return;
    }
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FWidgetNode& Node = Nodes[Data.Selected];
    const FWidgetRect& Rect = Place->Rect;
    const FWidgetRect& Parent = Place->Around;
    if (Place->Parent != IndexNone)
    {
        Picture.StrokeRect(Parent.Position, Parent.Position + Parent.Size, Colors.TextFaint);
    }
    Picture.StrokeRect(Rect.Position, Rect.Position + Rect.Size, Colors.Accent, LUILibrary::Scaled(1.5f));
    if (Node.Anchor == EWidgetAnchor::Fill)
    {
        return;
    }

    // A line from the point that it keeps to, and the handle away from it
    if (Node.Follow.IsEmpty())
    {
        const FVector2 Anchor = LWidgetEditorLibrary::GetAnchorPoint(Parent, Node.Anchor);
        Picture.DashedLine(Anchor, Rect.Position + Rect.Size * 0.5f, Colors.Accent, LUILibrary::Scaled(4.0f), LUILibrary::Scaled(3.0f));
        Picture.FillCircle(Anchor, LUILibrary::Scaled(3.0f), Colors.Accent);
    }
    const FVector2 Handle = LWidgetEditorLibrary::GetHandle(Rect, Node.Anchor);
    const FVector2 Half = FVector2(LUILibrary::Scaled(HandleHalf), LUILibrary::Scaled(HandleHalf));
    Picture.FillRect(Handle - Half, Handle + Half, Colors.Accent);
}

void WWidgetEditorWidget::HandleMouse(const WUICanvasWidget& Canvas, FVector2 Corner)
{
    const FVector2 Point = Canvas.GetMousePosition() - Corner;
    if (Data.Press.IsSet())
    {
        // The handle of the chosen widget is over every widget
        const FWidgetNode* const Chosen = LWidgetEditorLibrary::FindSelected(Data);
        const FWidgetPlace* const Place = LWidgetEditorLibrary::FindSelectedPlace(Data);
        const FVector2 Handle = Place != nullptr ? LWidgetEditorLibrary::GetHandle(Place->Rect, Chosen->Anchor) : FVector2();
        const float Reach = LUILibrary::Scaled(HandleHalf * 1.5f);
        const bool bHandle = Place != nullptr && Chosen->Anchor != EWidgetAnchor::Fill && LMathLibrary::Abs(Data.Press->X - Handle.X) <= Reach
            && LMathLibrary::Abs(Data.Press->Y - Handle.Y) <= Reach;
        if (!bHandle)
        {
            LWidgetEditorLibrary::SelectAt(Data, *Data.Press);
        }
        LWidgetEditorLibrary::StartDrag(Data, bHandle ? EWidgetDrag::Resize : EWidgetDrag::Move);
    }
    else if (Canvas.WasRightClicked())
    {
        LWidgetEditorLibrary::SelectAt(Data, Point);
        OpenMenu = Data.Selected != IndexNone ? WidgetMenuId : AddMenuId;
    }
    Data.Press = Canvas.WasClicked() ? TOptional<FVector2>(Point) : TOptional<FVector2>();
    if (Canvas.IsDragging(EUIMouseButton::Left))
    {
        LWidgetEditorLibrary::DragBy(Data, Canvas.GetMouseDelta() * (1.0f / Data.PictureScale));
    }
    else
    {
        LWidgetEditorLibrary::EndDrag(Data);
    }
}

void WWidgetEditorWidget::DrawAnchors()
{
    const FWidgetNode* const Chosen = LWidgetEditorLibrary::FindSelected(Data);
    if (Chosen == nullptr)
    {
        return;
    }

    // Nine places as on the screen, then the whole beside them
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FEnumInfo& Anchors = LReflectionLibrary::GetEnum<EWidgetAnchor>();
    const float Cell = LUILibrary::Scaled(22.0f);
    const float Gap = LUILibrary::Scaled(2.0f);
    const float Left = LUILibrary::Scaled(24.0f);
    const WUICanvasWidget Canvas("WidgetEditor.Anchors", FVector2(LUILibrary::GetAvailableSize().X, (Cell + Gap) * 3.0f + LUILibrary::Scaled(8.0f)));
    const FVector2 Mouse = Canvas.GetMousePosition();
    Canvas.Text(FVector2(Left, LUILibrary::Scaled(6.0f)), "Anchor", Colors.TextMuted);
    const float Start = LMathLibrary::Round(Canvas.GetSize().X * 0.44f);
    FStringView Hovered;
    for (int32 Index = 0; Index < Anchors.Values.Num(); ++Index)
    {
        const EWidgetAnchor Anchor = static_cast<EWidgetAnchor>(Anchors.Values[Index]);
        const bool bFill = Anchor == EWidgetAnchor::Fill;
        const FVector2 Min = bFill ? FVector2(Start + (Cell + Gap) * 3.0f + Gap * 2.0f, LUILibrary::Scaled(4.0f))
                                   : FVector2(Start + static_cast<float>(Index % 3) * (Cell + Gap), LUILibrary::Scaled(4.0f) + static_cast<float>(Index / 3) * (Cell + Gap));
        const FVector2 Max = Min + (bFill ? FVector2(Cell * 1.6f, Cell * 3.0f + Gap * 2.0f) : FVector2(Cell, Cell));
        const bool bOver = Canvas.IsHovered() && Mouse.X >= Min.X && Mouse.Y >= Min.Y && Mouse.X < Max.X && Mouse.Y < Max.Y;
        const bool bOn = Chosen->Anchor == Anchor;
        Canvas.FillRect(Min, Max, bOver ? Colors.Hover : Colors.Field, LUILibrary::Scaled(2.0f));
        Canvas.StrokeRect(Min, Max, bOn ? Colors.Accent : Colors.Line, 1.0f, LUILibrary::Scaled(2.0f));
        if (bFill)
        {
            Canvas.Text(FVector2(Min.X + LUILibrary::Scaled(7.0f), (Min.Y + Max.Y - LUILibrary::GetLineHeight(EUIFont::Text)) * 0.5f), "Fill",
                bOn ? Colors.Text : Colors.TextMuted);
        }
        else
        {
            Canvas.FillCircle((Min + Max) * 0.5f, LUILibrary::Scaled(bOn ? 4.0f : 2.0f), bOn ? Colors.Accent : Colors.TextFaint);
        }
        Hovered = bOver ? FStringView(Anchors.DisplayNames[Index]) : Hovered;
        if (bOver && Canvas.WasClicked())
        {
            LWidgetEditorLibrary::SetAnchor(Data, Anchor);
        }
    }
    if (!Hovered.IsEmpty())
    {
        LUILibrary::Tooltip(Hovered);
    }
}

void WWidgetEditorWidget::DrawMenus()
{
    if (!OpenMenu.IsEmpty())
    {
        LUILibrary::OpenPopupMenu(OpenMenu);
    }
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return LWidgetEditorLibrary::RunMenuItem(Data, Editor, Item);
    };
    if (LUILibrary::BeginPopupMenu(AddMenuId))
    {
        const TArray<FMenuItem> Items = LWidgetEditorLibrary::BuildAddMenu();
        WMenuListWidget::DrawAndRun(Items, Run);
        LUILibrary::EndPopupMenu();
    }
    if (LUILibrary::BeginPopupMenu(WidgetMenuId))
    {
        const TArray<FMenuItem> Items = LWidgetEditorLibrary::BuildWidgetMenu(Data);
        WMenuListWidget::DrawAndRun(Items, Run);
        LUILibrary::EndPopupMenu();
    }
}

void WWidgetEditorWidget::RunKeys()
{
    if (!LUILibrary::IsPanelFocused() || LWidgetEditorLibrary::FindSelected(Data) == nullptr)
    {
        return;
    }

    // Arrows move it by one unit, and by ten with Shift
    struct FNudgeKey final
    {
        FStringView Key;
        FVector2 Step;
    };
    static constexpr FNudgeKey Nudges[] = {FNudgeKey("Left", FVector2(-1.0f, 0.0f)), FNudgeKey("Right", FVector2(1.0f, 0.0f)),
        FNudgeKey("Up", FVector2(0.0f, -1.0f)), FNudgeKey("Down", FVector2(0.0f, 1.0f))};
    for (const FNudgeKey& Nudge : Nudges)
    {
        const FString Far = FString::Format("Shift {}", Nudge.Key);
        LUILibrary::HoldShortcut(Nudge.Key);
        LUILibrary::HoldShortcut(Far);
        if (LUILibrary::IsShortcutPressed(Nudge.Key))
        {
            LWidgetEditorLibrary::Nudge(Data, Nudge.Step);
        }
        if (LUILibrary::IsShortcutPressed(Far))
        {
            LWidgetEditorLibrary::Nudge(Data, Nudge.Step * 10.0f);
        }
    }
    LUILibrary::HoldShortcut("Del");
    LUILibrary::HoldShortcut("Ctrl D");
    if (LUILibrary::IsShortcutPressed("Del"))
    {
        LWidgetEditorLibrary::Delete(Data, Editor);
    }
    if (LUILibrary::IsShortcutPressed("Ctrl D"))
    {
        LWidgetEditorLibrary::Duplicate(Data, Editor);
    }
}
