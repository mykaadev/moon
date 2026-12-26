#include "Editor/ReferencesPanel/Tools/MReferencesTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Graphs/Libraries/LGraphPicturesLibrary.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ReferencesPanel/Libraries/LReferencesLibrary.h"
#include "EditorFramework/Graphs/Widgets/WGraphWidget.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "EditorFramework/Properties/Widgets/WAssetPickerWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"

// The widths of the details and of the find field, in UI pixels
static constexpr float DetailsWidth = 300.0f;
static constexpr float FindWidth = 170.0f;

MReferencesTool::MReferencesTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    LReferencesLibrary::RegisterCommands(*this, Data, Editor);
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

void MReferencesTool::Draw()
{
    LReferencesLibrary::Update(Data, Editor);
    DrawBar();
    if (Data.Picture.Nodes.IsEmpty())
    {
        LUILibrary::Space(8.0f);
        LUILibrary::TextWrapped("Pick an asset to see what uses it and what it uses.", EUITone::Faint);
        return;
    }
    LUILibrary::Space(4.0f);
    const FVector2 Room = LUILibrary::GetAvailableSize();
    const float Details = LUILibrary::Scaled(DetailsWidth);
    DrawGraph(FVector2(Room.X - Details - LUILibrary::GetItemSpacing().X, Room.Y));
    LUILibrary::SameLine();
    DrawDetails(FVector2(Details, Room.Y));
}

void MReferencesTool::DrawBar()
{
    {
        const MUIDisabledScope Disabled(Data.Back.IsEmpty());
        if (LUILibrary::IconButton(EUIIcon::ChevronLeft, "Back to the asset before"))
        {
            LReferencesLibrary::GoBack(Data, Editor);
        }
    }
    LUILibrary::SameLine();
    // Any asset of the project, with the one asset picker
    const FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    FPropertyPickerView Asset = LPropertiesLibrary::DescribeAssetField(Data.Asset, Context);
    if (!Data.Asset.IsValid())
    {
        Asset.Label = FString("Choose Asset\xE2\x80\xA6");
    }
    Asset.Tooltip = FString("Choose Asset\nPicks the asset whose links this panel shows.");
    const TFunction<FPropertyPickerView()> GetAssets = [this, &Context]()
    {
        return LPropertiesLibrary::DescribeAssets(FName(), Data.Asset, Context, false);
    };
    const TOptional<FAssetId> Picked = WAssetPickerWidget::Draw(
        "References.Pick", Asset, GetAssets, EUIIcon::Search, LUILibrary::GetStyle().Colors.TextMuted, LUILibrary::Scaled(200.0f), Context.Assets);
    if (Picked.IsSet())
    {
        LReferencesLibrary::Show(Data, Editor, Picked.GetValue());
    }
    LUILibrary::SameLine(12.0f);
    LUILibrary::AlignToFields();
    LUILibrary::Text("Levels", EUITone::Muted);
    LUILibrary::SameLine();
    static constexpr FStringView Levels[] = {"1", "2"};
    static constexpr FStringView Tooltips[] = {"1 Level\nShows only the asset's own links.", "2 Levels\nAlso shows the links of what it links to."};
    int32 Level = Data.Depth - 1;
    bool bChanged = LUILibrary::Segmented("References.Levels", Levels, Level, Tooltips);
    Data.Depth = Level + 1;
    LUILibrary::SameLine(12.0f);
    bChanged |= LUILibrary::Checkbox("Used By", Data.bUsers);
    LUILibrary::Tooltip("Used By\nShows the assets that use this one, on the left.");
    LUILibrary::SameLine(12.0f);
    bChanged |= LUILibrary::Checkbox("Uses", Data.bUses);
    LUILibrary::Tooltip("Uses\nShows the assets this one uses, on the right.");
    LUILibrary::SameLine(12.0f);
    if (LUILibrary::IconButton(EUIIcon::RefreshCw, "Read the links again, with what is not saved yet"))
    {
        LReferencesLibrary::Refresh(Data, Editor);
    }
    else if (bChanged)
    {
        Data.ViewState = FGraphViewState();
        LReferencesLibrary::Build(Data, Editor);
    }
    LUILibrary::SameLine(12.0f);
    WGraphWidget::DrawFind(Data.Picture, Data.ViewState, LUILibrary::Scaled(FindWidth));
}

void MReferencesTool::DrawGraph(FVector2 Size)
{
    LGraphPicturesLibrary::PlaceColumns(Data.Picture, WGraphWidget::GetRoom(Size));
    const int32 Clicked = WGraphWidget::Draw(LReferencesLibrary::GraphKind, Editor, Data.Picture, Data.ViewState, Size);
    if (Clicked != IndexNone)
    {
        LReferencesLibrary::Show(Data, Editor, Data.Picture.Nodes[Clicked].Asset);
    }
}

void MReferencesTool::DrawDetails(FVector2 Size)
{
    LUILibrary::BeginPanel("ReferenceDetails", Size, EUISurface::Panel);
    const FGraphNodeView Node = Data.Picture.Nodes[0];
    LUILibrary::Heading(Node.Title);
    if (LUILibrary::BeginProperties("Facts"))
    {
        if (!Node.bBroken)
        {
            LUILibrary::Property("Path");
            LUILibrary::TextWrapped(Node.Tooltip);
        }
        LUILibrary::Property("Type");
        LUILibrary::Text(Node.Detail, Node.bBroken ? EUITone::Error : EUITone::Normal);
        if (Data.bUsers)
        {
            LUILibrary::Property("Used by");
            LUILibrary::Text(FString::Format("{}", LReferencesLibrary::GetNames(Data, -1).Num()));
        }
        if (Data.bUses)
        {
            LUILibrary::Property("Uses");
            LUILibrary::Text(FString::Format("{}", LReferencesLibrary::GetNames(Data, 1).Num()));
        }
        LUILibrary::EndProperties();
    }
    if (!Data.Problem.IsEmpty())
    {
        LUILibrary::Space(4.0f);
        LUILibrary::TextWrapped(Data.Problem, EUITone::Error);
    }
    if (!Node.bBroken)
    {
        LUILibrary::Space(6.0f);
        LUILibrary::SectionLabel("If you delete it");
        LUILibrary::TextWrapped(Data.DeleteText, EUITone::Muted);
        LUILibrary::Space(6.0f);
        const FCommandArguments Asset = FCommandArguments().SetArgument("asset", Node.Asset.ToString());
        if (LUILibrary::Button("Open", EUIButton::Outline))
        {
            (void)Editor.RunCommand("asset.open", Asset);
        }
        LUILibrary::Tooltip("Open\nOpens the asset in its editor.");
        LUILibrary::SameLine();
        if (LUILibrary::Button("Show in Content Browser", EUIButton::Outline))
        {
            (void)Editor.RunCommand("content.browse", Asset);
        }
        LUILibrary::Tooltip("Show in Content Browser\nShows the asset in its folder in the Content Browser.");
    }
    LUILibrary::EndPanel();
}
