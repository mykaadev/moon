#include "ReferencesPanel/UI/SReferencesPanel.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommandArguments.h"
#include "Common/Library/FEditorFields.h"
#include "Graphs/Library/FGraphPictures.h"
#include "Graphs/UI/SGraph.h"
#include "MEditor.h"
#include "Properties/Library/FProperties.h"
#include "Properties/UI/SAssetPicker.h"
#include "ReferencesPanel/Library/FReferences.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIScopes.h"

// The widths of the details and of the find field, in UI pixels
static constexpr float DetailsWidth = 300.0f;
static constexpr float FindWidth = 170.0f;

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
    if (Data.Picture.Nodes.IsEmpty())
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
        Data.ViewState = FGraphViewState();
        FReferences::Build(Data, Editor);
    }
    SUI::SameLine(12.0f);
    SGraph::DrawFind(Data.Picture, Data.ViewState, SUI::Scaled(FindWidth));
}

void SReferencesPanel::DrawGraph(FVector2 Size)
{
    FGraphPictures::PlaceColumns(Data.Picture, SGraph::GetRoom(Size));
    const int32 Clicked = SGraph::Draw(FReferences::GraphKind, Editor, Data.Picture, Data.ViewState, Size);
    if (Clicked != IndexNone)
    {
        FReferences::Show(Data, Editor, Data.Picture.Nodes[Clicked].Asset);
    }
}

void SReferencesPanel::DrawDetails(FVector2 Size)
{
    SUI::BeginPanel("ReferenceDetails", Size, EUISurface::Panel);
    const FGraphNodeView Node = Data.Picture.Nodes[0];
    SUI::Heading(Node.Title);
    if (SUI::BeginProperties("Facts"))
    {
        if (!Node.bBroken)
        {
            SUI::Property("Path");
            SUI::TextWrapped(Node.Tooltip);
        }
        SUI::Property("Type");
        SUI::Text(Node.Detail, Node.bBroken ? EUITone::Error : EUITone::Normal);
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
    if (!Node.bBroken)
    {
        SUI::Space(6.0f);
        SUI::SectionLabel("If you delete it");
        SUI::TextWrapped(Data.DeleteText, EUITone::Muted);
        SUI::Space(6.0f);
        const MCommandArguments Asset = MCommandArguments().SetArgument("asset", Node.Asset.ToString());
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
