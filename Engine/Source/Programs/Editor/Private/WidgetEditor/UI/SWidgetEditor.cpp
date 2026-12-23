#include "WidgetEditor/UI/SWidgetEditor.h"

#include "GameUI/Library/FWidgetTrees.h"
#include "MEditor.h"
#include "Menus/UI/SMenuList.h"
#include "UI/Data/FUIValueField.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "WidgetEditor/Data/FWidgetEditorData.h"
#include "WidgetEditor/Library/FWidgetEditor.h"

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

SWidgetEditor::SWidgetEditor(MEditor& InEditor, FWidgetEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void SWidgetEditor::Draw(FVector2 Size)
{
    FWidgetEditor::Refresh(Data, Editor);
    if (!Data.Screen.IsValid())
    {
        SUI::BeginRegion("WidgetEditor.Problem", Size);
        SUI::TextWrapped(FString::Format("The file cannot be read. {}", Data.Problem), EUITone::Error);
        SUI::EndRegion();
        return;
    }
    const float Left = FMath::Round(FMath::Min(SUI::Scaled(ListWidth), Size.X * 0.4f));
    const float Top = FMath::Round(Size.Y * ListShare);
    SUI::BeginGroup();
    DrawList(FVector2(Left, Top));
    DrawPreviewValues(FVector2(Left, SUI::GetAvailableSize().Y));
    SUI::EndGroup();
    SUI::SameLine(0.0f);
    DrawScreen(FVector2(Size.X - Left, Size.Y));
    DrawMenus();
    RunKeys();
}

void SWidgetEditor::DrawList(FVector2 Size)
{
    SUI::BeginRegion("WidgetEditor.List", Size, true);
    SUI::TextInFont("Widgets", EUIFont::Strong);
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth("Add Widget", EUIIcon::Plus));
    if (SUI::Button("Add Widget", EUIButton::Ghost, EUIIcon::Plus))
    {
        OpenMenu = AddMenuId;
    }
    SUI::Tooltip("Adds a widget, inside the chosen panel");
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Name"), FUIColumn::Fixed("Type", 76.0f)};
    const int32 Count = Data.Screen->GetTree().Nodes.Num();
    if (Count == 0)
    {
        SUI::TextWrapped("The screen is empty. Add a text, a bar or a button.", EUITone::Faint);
    }
    else if (SUI::BeginTable("WidgetEditor.Rows", Columns, 0.0f, false))
    {
        // A drop changes the tree, and the rows follow in the next frame
        for (int32 Index = 0; Index < Count && Index < Data.Screen->GetTree().Nodes.Num(); ++Index)
        {
            DrawRow(Index);
        }
        SUI::EndTable();
    }
    SUI::EndRegion();
}

void SWidgetEditor::DrawRow(int32 Index)
{
    const FWidgetNode& Node = Data.Screen->GetTree().Nodes[Index];
    const FString Type = Node.Type == EWidgetType::Custom ? Node.Class : FString(FReflection::GetEnum<EWidgetType>().Names[static_cast<int32>(Node.Type)]);
    const float Indent = static_cast<float>(FWidgetTrees::GetDepth(Data.Screen->GetTree(), Index)) * 14.0f;
    SUI::TableRow();
    SUI::TableColumn();
    if (SUI::SelectableRow(FString::Format("Widget.{}", Index), Index == Data.Selected))
    {
        Data.Selected = Index;
    }
    if (SUI::WasRightClicked())
    {
        Data.Selected = Index;
        OpenMenu = WidgetMenuId;
    }
    SUI::Tooltip(FString::Format("{}\nClick to select. Drag onto another widget to put it inside. Right-click for more.", Node.Name));
    if (SUI::BeginDragSource(WidgetDrag, FString::Format("{}", Index)))
    {
        SUI::Text(Node.Name);
        SUI::EndDragSource();
    }
    const FUIDrop Drop = SUI::GetDrop(WidgetDrag);
    SUI::IndentGuides(static_cast<int32>(Indent / 14.0f), 14.0f);
    SUI::Indent(Indent);
    SUI::Icon(FWidgetEditor::GetIcon(Node.Type), EUITone::Muted);
    SUI::SameLine(6.0f);
    SUI::Text(Node.Name);
    SUI::Unindent(Indent);
    SUI::TableColumn();
    SUI::TextClipped(Type, SUI::GetAvailableSize().X, EUITone::Faint);
    if (const TOptional<int32> Dropped = Drop.bDropped ? FString(Drop.Payload).ToInt32() : TOptional<int32>())
    {
        FWidgetEditor::PutIn(Data, Editor, *Dropped, Index);
    }
}

void SWidgetEditor::DrawPreviewValues(FVector2 Size)
{
    SUI::BeginRegion("WidgetEditor.Values", Size, true);
    SUI::TextInFont("Preview Values", EUIFont::Strong);
    SUI::Tooltip("Only for this picture. In the game, the code and the components give them");
    if (Data.Names.IsEmpty())
    {
        SUI::TextWrapped("No widget needs a value yet. Write {Score} in a text to show one.", EUITone::Faint);
    }
    else if (SUI::BeginProperties("WidgetEditor.Names"))
    {
        for (const FWidgetPreviewView& Name : Data.Names)
        {
            DrawPreviewValue(Name);
        }
        SUI::EndProperties();
    }
    SUI::EndRegion();
}

void SWidgetEditor::DrawPreviewValue(const FWidgetPreviewView& Name)
{
    const FString& Text = Name.Binding.Name;
    const FString Id = FString::Format("##Preview.{}.{}", static_cast<int32>(Name.Binding.Type), Text);
    SUI::Property(Text);
    SUI::Tooltip(Name.Source);
    if (Name.bWrong)
    {
        SUI::Icon(EUIIcon::TriangleAlert, EUITone::Warning);
        SUI::Tooltip(Name.Source);
        SUI::SameLine();
    }
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    switch (Name.Binding.Type)
    {
    case EWidgetBinding::Text:
        (void)SUI::TextField(Id, *Data.Preview.Texts.Find(Text));
        break;
    case EWidgetBinding::Number:
        (void)SUI::SliderFloat(Id, *Data.Preview.Numbers.Find(Text), 0.0f, 1.0f);
        break;
    case EWidgetBinding::Flag:
        (void)SUI::Checkbox(Id, *Data.Preview.Flags.Find(Text));
        SUI::Tooltip(FString::Format("{}\nTurns this value on or off in the preview only.", Text));
        break;
    case EWidgetBinding::Color:
    {
        const FColor* const Given = Data.Preview.Colors.Find(Text);
        FColor Color = Given != nullptr ? *Given : FColor::White();
        if (SUI::ColorHexField(Id, Color))
        {
            Data.Preview.Colors.Add(Text, Color);
        }
        break;
    }
    case EWidgetBinding::Point:
        SUI::Text("the middle", EUITone::Faint);
        break;
    }
}

void SWidgetEditor::DrawScreen(FVector2 Size)
{
    SUI::BeginRegion("WidgetEditor.Screen", Size, true);
    TArray<FStringView> Names;
    TArray<FStringView> Summaries;
    for (const FWidgetResolution& Resolution : FWidgetEditor::GetResolutions())
    {
        Names.Add(Resolution.Name);
        Summaries.Add(Resolution.Summary);
    }
    SUI::AlignToFields();
    SUI::Text("Preview at", EUITone::Muted);
    SUI::SameLine();
    (void)SUI::Segmented("WidgetEditor.Size", Names, Data.Resolution, Summaries);
    SUI::SameLine();
    (void)SUI::Checkbox("Safe Area", Data.bSafeArea);
    SUI::Tooltip("Outlines the part that every display shows");

    const FVector2 Resolution = FWidgetEditor::GetResolutions()[Data.Resolution].Size;
    SUI::SameLine();
    SUI::TextInFont(FString::Format("{:.0f} \xC3\x97 {:.0f}", Resolution.X, Resolution.Y), EUIFont::Small, EUITone::Faint);
    DrawPicture(Resolution);
    SUI::EndRegion();
}

void SWidgetEditor::DrawPicture(FVector2 Resolution)
{
    const FVector2 Room = SUI::GetAvailableSize();
    const SUICanvas Canvas("WidgetEditor.Canvas", Room);
    const float Margin = SUI::Scaled(PictureMargin);
    const float Fit = FMath::Max(0.01f, FMath::Min((Room.X - Margin * 2.0f) / Resolution.X, (Room.Y - Margin * 2.0f) / Resolution.Y));
    const FVector2 Picture = FVector2(FMath::Floor(Resolution.X * Fit), FMath::Floor(Resolution.Y * Fit));
    const FVector2 Corner = FVector2(FMath::Floor((Room.X - Picture.X) * 0.5f), FMath::Floor((Room.Y - Picture.Y) * 0.5f));
    for (const FWidgetPreviewView& Name : Data.Names)
    {
        if (Name.Binding.Type == EWidgetBinding::Point)
        {
            Data.Preview.Points.Add(Name.Binding.Name, Picture * 0.5f);
        }
    }
    const FUIColors& Colors = SUI::GetStyle().Colors;
    Data.PictureScale = Data.Screen->GetScale(Picture.Y);
    {
        const SUICanvas Shown(Canvas.GetOrigin() + Corner, Picture, EUICanvasLayer::CurrentPanel);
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

void SWidgetEditor::DrawSelection(const SUICanvas& Picture) const
{
    const TArray<FWidgetRect>& Rects = Data.Screen->GetRects();
    const TArray<FWidgetNode>& Nodes = Data.Screen->GetTree().Nodes;
    if (!Nodes.IsValidIndex(Data.Selected) || !Rects.IsValidIndex(Data.Selected))
    {
        return;
    }
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FWidgetNode& Node = Nodes[Data.Selected];
    const FWidgetRect& Rect = Rects[Data.Selected];
    FWidgetRect Parent;
    Parent.Size = Picture.GetSize();
    if (Rects.IsValidIndex(Node.ParentIndex))
    {
        Parent = Rects[Node.ParentIndex];
        Picture.StrokeRect(Parent.Position, Parent.Position + Parent.Size, Colors.TextFaint);
    }
    Picture.StrokeRect(Rect.Position, Rect.Position + Rect.Size, Colors.Accent, SUI::Scaled(1.5f));
    if (Node.Anchor == EWidgetAnchor::Fill)
    {
        return;
    }

    // A line from the point that it keeps to, and the handle away from it
    if (Node.Follow.IsEmpty())
    {
        const FVector2 Anchor = FWidgetEditor::GetAnchorPoint(Parent, Node.Anchor);
        Picture.DashedLine(Anchor, Rect.Position + Rect.Size * 0.5f, Colors.Accent, SUI::Scaled(4.0f), SUI::Scaled(3.0f));
        Picture.FillCircle(Anchor, SUI::Scaled(3.0f), Colors.Accent);
    }
    const FVector2 Handle = FWidgetEditor::GetHandle(Rect, Node.Anchor);
    const FVector2 Half = FVector2(SUI::Scaled(HandleHalf), SUI::Scaled(HandleHalf));
    Picture.FillRect(Handle - Half, Handle + Half, Colors.Accent);
}

void SWidgetEditor::HandleMouse(const SUICanvas& Canvas, FVector2 Corner)
{
    const FVector2 Point = Canvas.GetMousePosition() - Corner;
    if (Data.Press.IsSet())
    {
        // The handle of the chosen widget is over every widget
        const FWidgetNode* const Chosen = FWidgetEditor::FindSelected(Data);
        const FVector2 Handle = Chosen != nullptr ? FWidgetEditor::GetHandle(Data.Screen->GetRects()[Data.Selected], Chosen->Anchor) : FVector2();
        const float Reach = SUI::Scaled(HandleHalf * 1.5f);
        const bool bHandle = Chosen != nullptr && Chosen->Anchor != EWidgetAnchor::Fill && FMath::Abs(Data.Press->X - Handle.X) <= Reach
            && FMath::Abs(Data.Press->Y - Handle.Y) <= Reach;
        if (!bHandle)
        {
            FWidgetEditor::SelectAt(Data, *Data.Press);
        }
        FWidgetEditor::StartDrag(Data, bHandle ? EWidgetDrag::Resize : EWidgetDrag::Move);
    }
    else if (Canvas.WasRightClicked())
    {
        FWidgetEditor::SelectAt(Data, Point);
        OpenMenu = Data.Selected != IndexNone ? WidgetMenuId : AddMenuId;
    }
    Data.Press = Canvas.WasClicked() ? TOptional<FVector2>(Point) : TOptional<FVector2>();
    if (Canvas.IsDragging(EUIMouseButton::Left))
    {
        FWidgetEditor::DragBy(Data, Canvas.GetMouseDelta() * (1.0f / Data.PictureScale));
    }
    else
    {
        FWidgetEditor::EndDrag(Data);
    }
}

void SWidgetEditor::DrawAnchors()
{
    const FWidgetNode* const Chosen = FWidgetEditor::FindSelected(Data);
    if (Chosen == nullptr)
    {
        return;
    }

    // Nine places as on the screen, then the whole beside them
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FEnumInfo& Anchors = FReflection::GetEnum<EWidgetAnchor>();
    const float Cell = SUI::Scaled(22.0f);
    const float Gap = SUI::Scaled(2.0f);
    const float Left = SUI::Scaled(24.0f);
    const SUICanvas Canvas("WidgetEditor.Anchors", FVector2(SUI::GetAvailableSize().X, (Cell + Gap) * 3.0f + SUI::Scaled(8.0f)));
    const FVector2 Mouse = Canvas.GetMousePosition();
    Canvas.Text(FVector2(Left, SUI::Scaled(6.0f)), "Anchor", Colors.TextMuted);
    const float Start = FMath::Round(Canvas.GetSize().X * 0.44f);
    FStringView Hovered;
    for (int32 Index = 0; Index < Anchors.Values.Num(); ++Index)
    {
        const EWidgetAnchor Anchor = static_cast<EWidgetAnchor>(Anchors.Values[Index]);
        const bool bFill = Anchor == EWidgetAnchor::Fill;
        const FVector2 Min = bFill ? FVector2(Start + (Cell + Gap) * 3.0f + Gap * 2.0f, SUI::Scaled(4.0f))
                                   : FVector2(Start + static_cast<float>(Index % 3) * (Cell + Gap), SUI::Scaled(4.0f) + static_cast<float>(Index / 3) * (Cell + Gap));
        const FVector2 Max = Min + (bFill ? FVector2(Cell * 1.6f, Cell * 3.0f + Gap * 2.0f) : FVector2(Cell, Cell));
        const bool bOver = Canvas.IsHovered() && Mouse.X >= Min.X && Mouse.Y >= Min.Y && Mouse.X < Max.X && Mouse.Y < Max.Y;
        const bool bOn = Chosen->Anchor == Anchor;
        Canvas.FillRect(Min, Max, bOver ? Colors.Hover : Colors.Field, SUI::Scaled(2.0f));
        Canvas.StrokeRect(Min, Max, bOn ? Colors.Accent : Colors.Line, 1.0f, SUI::Scaled(2.0f));
        if (bFill)
        {
            Canvas.Text(FVector2(Min.X + SUI::Scaled(7.0f), (Min.Y + Max.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f), "Fill",
                bOn ? Colors.Text : Colors.TextMuted);
        }
        else
        {
            Canvas.FillCircle((Min + Max) * 0.5f, SUI::Scaled(bOn ? 4.0f : 2.0f), bOn ? Colors.Accent : Colors.TextFaint);
        }
        Hovered = bOver ? FStringView(Anchors.DisplayNames[Index]) : Hovered;
        if (bOver && Canvas.WasClicked())
        {
            FWidgetEditor::SetAnchor(Data, Anchor);
        }
    }
    if (!Hovered.IsEmpty())
    {
        SUI::Tooltip(Hovered);
    }
}

void SWidgetEditor::DrawMenus()
{
    if (!OpenMenu.IsEmpty())
    {
        SUI::OpenPopupMenu(OpenMenu);
    }
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return FWidgetEditor::RunMenuItem(Data, Editor, Item);
    };
    if (SUI::BeginPopupMenu(AddMenuId))
    {
        const TArray<FMenuItem> Items = FWidgetEditor::BuildAddMenu(Editor);
        SMenuList::DrawAndRun(Items, Run);
        SUI::EndPopupMenu();
    }
    if (SUI::BeginPopupMenu(WidgetMenuId))
    {
        const TArray<FMenuItem> Items = FWidgetEditor::BuildWidgetMenu(Data);
        SMenuList::DrawAndRun(Items, Run);
        SUI::EndPopupMenu();
    }
}

void SWidgetEditor::RunKeys()
{
    if (!SUI::IsPanelFocused() || FWidgetEditor::FindSelected(Data) == nullptr)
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
        SUI::HoldShortcut(Nudge.Key);
        SUI::HoldShortcut(Far);
        if (SUI::IsShortcutPressed(Nudge.Key))
        {
            FWidgetEditor::Nudge(Data, Nudge.Step);
        }
        if (SUI::IsShortcutPressed(Far))
        {
            FWidgetEditor::Nudge(Data, Nudge.Step * 10.0f);
        }
    }
    SUI::HoldShortcut("Del");
    SUI::HoldShortcut("Ctrl D");
    if (SUI::IsShortcutPressed("Del"))
    {
        FWidgetEditor::Delete(Data, Editor);
    }
    if (SUI::IsShortcutPressed("Ctrl D"))
    {
        FWidgetEditor::Duplicate(Data, Editor);
    }
}
