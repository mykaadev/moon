#include "ReferencesPanel/UI/SReferencesPanel.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommandArguments.h"
#include "Common/Library/FEditorFields.h"
#include "MEditor.h"
#include "Properties/Library/FProperties.h"
#include "Properties/UI/SAssetPicker.h"
#include "ReferencesPanel/Library/FReferences.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

// The sizes of the graph, in UI pixels
static constexpr float DetailsWidth = 300.0f;
static constexpr float NodeWidth = 176.0f;
static constexpr float NodeHeight = 36.0f;
static constexpr float RowHeight = 46.0f;
static constexpr float LeastGap = 40.0f;
static constexpr float LabelHeight = 24.0f;

// The points that a line's curve is drawn through
static constexpr int32 CurvePoints = 20;

SReferencesPanel::SReferencesPanel(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FReferences::RegisterCommands(*this, Data, Editor);
    FUIPanelDesc Panel(FEditorPanels::References, "Reference Viewer");
    Panel.Group = FUIPanelGroups::Editor;
    Panel.Icon = EUIIcon::Link;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.DefaultSize = FVector2(1100.0f, 520.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void SReferencesPanel::Draw()
{
    FReferences::Update(Data, Editor);
    DrawBar();
    if (Data.Nodes.IsEmpty())
    {
        SUI::Space(8.0f);
        SUI::TextWrapped("Pick an asset to see what uses it and what it uses.", EUITone::Faint);
        return;
    }
    SUI::Space(4.0f);
    const FVector2 Room = SUI::GetAvailableSize();
    const float Details = SUI::Scaled(DetailsWidth);
    DrawGraph(FVector2(Room.X - Details - SUI::GetItemSpacing().X, Room.Y));
    SUI::SameLine();
    DrawDetails(FVector2(Details, Room.Y));
}

void SReferencesPanel::DrawBar()
{
    {
        const SUIDisabledScope Disabled(Data.Back.IsEmpty());
        if (SUI::IconButton(EUIIcon::ChevronLeft, "Back to the asset before"))
        {
            FReferences::GoBack(Data, Editor);
        }
    }
    SUI::SameLine();
    // Any asset of the project, with the one asset picker
    const FPropertyGridContext Context = FEditorFields::MakeContext(Editor);
    FPropertyPickerView Asset = FProperties::DescribeAssetField(Data.Asset, Context);
    if (!Data.Asset.IsValid())
    {
        Asset.Label = FString("Choose Asset\xE2\x80\xA6");
    }
    Asset.Tooltip = FString("Choose Asset\nPicks the asset whose links this panel shows.");
    const TFunction<FPropertyPickerView()> GetAssets = [this, &Context]()
    {
        return FProperties::DescribeAssets(FName(), Data.Asset, Context, false);
    };
    const TOptional<FAssetId> Picked = SAssetPicker::Draw(
        "References.Pick", Asset, GetAssets, EUIIcon::Search, SUI::GetStyle().Colors.TextMuted, SUI::Scaled(200.0f), Context.Assets);
    if (Picked.IsSet())
    {
        FReferences::Show(Data, Editor, Picked.GetValue());
    }
    SUI::SameLine(12.0f);
    SUI::AlignToFields();
    SUI::Text("Levels", EUITone::Muted);
    SUI::SameLine();
    static constexpr FStringView Levels[] = {"1", "2"};
    static constexpr FStringView Tooltips[] = {"1 Level\nShows only the asset's own links.", "2 Levels\nAlso shows the links of what it links to."};
    int32 Level = Data.Depth - 1;
    bool bChanged = SUI::Segmented("References.Levels", Levels, Level, Tooltips);
    Data.Depth = Level + 1;
    SUI::SameLine(12.0f);
    bChanged |= SUI::Checkbox("Used By", Data.bUsers);
    SUI::Tooltip("Used By\nShows the assets that use this one, on the left.");
    SUI::SameLine(12.0f);
    bChanged |= SUI::Checkbox("Uses", Data.bUses);
    SUI::Tooltip("Uses\nShows the assets this one uses, on the right.");
    SUI::SameLine(12.0f);
    if (SUI::IconButton(EUIIcon::RefreshCw, "Read the links again, with what is not saved yet"))
    {
        FReferences::Refresh(Data, Editor);
    }
    else if (bChanged)
    {
        FReferences::Build(Data, Editor);
    }
}

void SReferencesPanel::DrawGraph(FVector2 Size)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    FAssetId Clicked;
    SUI::BeginRegion("Graph", Size);
    {
        const FVector2 Shown = SUI::GetAvailableSize();
        const float Row = SUI::Scaled(RowHeight);
        const float Top = SUI::Scaled(LabelHeight);
        const FVector2 Full = FVector2(Shown.X, FMath::Max(Shown.Y, Top + Row * static_cast<float>(Data.MostRows)));
        const SUICanvas Canvas("Graph", Full);
        Canvas.FillRect(FVector2(), Full, Colors.Field);
        Canvas.Text(FVector2(SUI::Scaled(10.0f), SUI::Scaled(6.0f)), "Used by", Colors.TextFaint);
        Canvas.Text(FVector2(Full.X - SUI::MeasureText("Uses") - SUI::Scaled(10.0f), SUI::Scaled(6.0f)), "Uses", Colors.TextFaint);

        // A column that fits stands in the middle of the view, a longer one starts at its top
        const int32 Columns = Data.Depth * 2 + 1;
        const float Step = Full.X / static_cast<float>(Columns);
        const FVector2 Box = FVector2(FMath::Min(SUI::Scaled(NodeWidth), Step - SUI::Scaled(LeastGap)), SUI::Scaled(NodeHeight));
        TArray<int32> Rows;
        Rows.SetNum(Columns);
        for (const FReferenceNode& Node : Data.Nodes)
        {
            ++Rows[Node.Column + Data.Depth];
        }
        TArray<FVector2> Centers;
        for (const FReferenceNode& Node : Data.Nodes)
        {
            const int32 Column = Node.Column + Data.Depth;
            const float Height = Row * static_cast<float>(Rows[Column]);
            const float Start = FMath::Max(Top, Top + (Shown.Y - Top - Height) * 0.5f);
            Centers.Add(FVector2((static_cast<float>(Column) + 0.5f) * Step, Start + (static_cast<float>(Node.Row) + 0.5f) * Row));
        }
        for (const FReferenceEdge& Edge : Data.Edges)
        {
            DrawEdge(Canvas, Edge, Centers, Box.X);
        }
        const FVector2 Mouse = Canvas.GetMousePosition();
        for (int32 Index = 0; Index < Data.Nodes.Num(); ++Index)
        {
            const FReferenceNode& Node = Data.Nodes[Index];
            const FVector2 Offset = Mouse - Centers[Index];
            const bool bHovered = Canvas.IsHovered() && FMath::Abs(Offset.X) <= Box.X * 0.5f && FMath::Abs(Offset.Y) <= Box.Y * 0.5f;
            DrawNode(Canvas, Node, Centers[Index], Box, bHovered);
            if (bHovered)
            {
                SUI::Tooltip(Node.Tooltip);
                Clicked = Canvas.WasClicked() ? Node.Id : Clicked;
            }
        }
    }
    SUI::EndRegion();

    // Last, for it makes other boxes
    FReferences::Show(Data, Editor, Clicked);
}

void SReferencesPanel::DrawEdge(const SUICanvas& Canvas, const FReferenceEdge& Edge, TArrayView<const FVector2> Centers, float Width) const
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const bool bMissing = Data.Nodes[Edge.From].bMissing || Data.Nodes[Edge.To].bMissing;
    const bool bDirect = Edge.From == 0 || Edge.To == 0;
    const FColor Color = bMissing ? Colors.Error : (bDirect ? Colors.Accent : Colors.TextDim);
    const float Thickness = SUI::Scaled(bDirect ? 1.8f : 1.3f);
    const FVector2 From = Centers[Edge.From] + FVector2(Width * 0.5f, 0.0f);
    const FVector2 To = Centers[Edge.To] - FVector2(Width * 0.5f, 0.0f);
    TArray<FVector2> Points;
    for (int32 Index = 0; Index <= CurvePoints; ++Index)
    {
        // It leaves and arrives level, and crosses over in between
        const float Alpha = static_cast<float>(Index) / static_cast<float>(CurvePoints);
        Points.Add(FVector2(FMath::Lerp(From.X, To.X, Alpha), FMath::Lerp(From.Y, To.Y, Alpha * Alpha * (3.0f - 2.0f * Alpha))));
    }
    if (!bMissing)
    {
        Canvas.Polyline(Points, Color, Thickness);
        return;
    }
    for (int32 Index = 0; Index < CurvePoints; Index += 2)
    {
        Canvas.Line(Points[Index], Points[Index + 1], Color, Thickness);
    }
}

void SReferencesPanel::DrawNode(const SUICanvas& Canvas, const FReferenceNode& Node, FVector2 Center, FVector2 Size, bool bHovered)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const bool bPicked = Node.Column == 0;
    const FVector2 Min = Center - Size * 0.5f;
    const FVector2 Max = Center + Size * 0.5f;
    const float Rounding = SUI::Scaled(4.0f);
    const FColor Fill = bPicked ? Colors.ChipAccent : (Node.bMissing ? Colors.ChipError : (bHovered ? Colors.Hover : Colors.Panel));
    Canvas.FillRect(Min, Max, Fill, Rounding);
    Canvas.StrokeRect(Min, Max, bPicked ? Colors.Accent : (Node.bMissing ? Colors.DangerLine : Colors.Line), SUI::Scaled(1.0f), Rounding);
    Canvas.Icon(Node.Icon, FVector2(Min.X + SUI::Scaled(17.0f), Center.Y), SUI::Scaled(16.0f), Node.Color);
    const float Left = Min.X + SUI::Scaled(32.0f);
    const float Right = Max.X - SUI::Scaled(6.0f);
    Canvas.TextInBox(FVector2(Left, Min.Y + SUI::Scaled(3.0f)), FVector2(Right, Center.Y), Node.Name, Node.bMissing ? Colors.ChipErrorText : Colors.Text);
    Canvas.TextInBox(FVector2(Left, Center.Y), FVector2(Right, Max.Y - SUI::Scaled(2.0f)), Node.Type, Colors.TextFaint);
}

void SReferencesPanel::DrawDetails(FVector2 Size)
{
    SUI::BeginPanel("ReferenceDetails", Size, EUISurface::Panel);
    const FReferenceNode Node = Data.Nodes[0];
    SUI::Heading(Node.Name);
    if (SUI::BeginProperties("Facts"))
    {
        if (!Node.bMissing)
        {
            SUI::Property("Path");
            SUI::TextWrapped(Node.Tooltip);
        }
        SUI::Property("Type");
        SUI::Text(Node.Type, Node.bMissing ? EUITone::Error : EUITone::Normal);
        if (Data.bUsers)
        {
            SUI::Property("Used by");
            SUI::Text(FString::Format("{}", FReferences::GetNames(Data, -1).Num()));
        }
        if (Data.bUses)
        {
            SUI::Property("Uses");
            SUI::Text(FString::Format("{}", FReferences::GetNames(Data, 1).Num()));
        }
        SUI::EndProperties();
    }
    if (!Data.Problem.IsEmpty())
    {
        SUI::Space(4.0f);
        SUI::TextWrapped(Data.Problem, EUITone::Error);
    }
    if (!Node.bMissing)
    {
        SUI::Space(6.0f);
        SUI::SectionLabel("If you delete it");
        SUI::TextWrapped(Data.DeleteText, EUITone::Muted);
        SUI::Space(6.0f);
        const MCommandArguments Asset = MCommandArguments().SetArgument("asset", Node.Id.ToString());
        if (SUI::Button("Open", EUIButton::Outline))
        {
            (void)Editor.RunCommand("asset.open", Asset);
        }
        SUI::Tooltip("Open\nOpens the asset in its editor.");
        SUI::SameLine();
        if (SUI::Button("Show in Content Browser", EUIButton::Outline))
        {
            (void)Editor.RunCommand("content.browse", Asset);
        }
        SUI::Tooltip("Show in Content Browser\nShows the asset in its folder in the Content Browser.");
    }
    SUI::EndPanel();
}
