#include "Editor/AssetViewerPanel/Widgets/WAssetViewerPanelWidget.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.h"
#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The facts column's width in UI pixels, and the most of the panel's width it takes
static constexpr float ColumnWidth = 300.0f;
static constexpr float MaxColumnShare = 0.45f;

// The share of the column's width the labels take
static constexpr float LabelShare = 0.44f;

WAssetViewerPanelWidget::WAssetViewerPanelWidget(MEditor& InEditor, const FAssetEntry& Entry)
    : Editor(InEditor), PanelId(FString::Format("Asset.{}", Entry.Id.ToString()))
{
    SeenChanges = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangeCount();
    LAssetViewerLibrary::Open(Data, Editor, Entry);
}

WAssetViewerPanelWidget::~WAssetViewerPanelWidget()
{
    LAssetViewerLibrary::Stop(Data, Editor);
}

FString WAssetViewerPanelWidget::GetTitle() const
{
    const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Data.Type);
    return FString::Format("{}  {}", LUILibrary::IconText(Type != nullptr ? Type->Icon : EUIIcon::Package), LAssetViewerLibrary::GetTitle(Data, Editor));
}

TResult<void> WAssetViewerPanelWidget::Select(FStringView Name)
{
    return Data.AssetEditor.IsValid() ? Data.AssetEditor->Select(Name) : MakeError("This asset has no parts to choose.");
}

TResult<FString> WAssetViewerPanelWidget::Play()
{
    return Data.AssetEditor.IsValid() ? Data.AssetEditor->Play() : MakeError("This asset does not play.");
}

void WAssetViewerPanelWidget::Draw()
{
    // The bar, then the asset with the facts column on its right
    bFocused = LUILibrary::IsPanelFocused();
    LAssetViewerLibrary::Refresh(Data, Editor);
    if (!Data.Asset.IsValid())
    {
        return;
    }
    ReadMissed();
    DrawBar();
    const FVector2 Room = LUILibrary::GetAvailableSize();
    const float Column = LMathLibrary::Round(LMathLibrary::Min(LUILibrary::Scaled(ColumnWidth), Room.X * MaxColumnShare));
    const FVector2 View = FVector2(Room.X - Column, Room.Y);
    if (Data.AssetEditor.IsValid())
    {
        Data.AssetEditor->DrawView(View);
    }
    else
    {
        DrawNothing(View);
    }
    LUILibrary::SameLine(0.0f);
    DrawFacts(FVector2(Column, Room.Y));
}

void WAssetViewerPanelWidget::ReadMissed()
{
    // The library follows what changed in this frame; a tab behind another one is not drawn, so it missed the frames before
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const bool bMissed = Registry.GetChangedAssets(SeenChanges).Contains(Data.Asset) && !Registry.GetChangedAssets().Contains(Data.Asset);
    SeenChanges = Registry.GetChangeCount();
    if (!bMissed)
    {
        return;
    }
    if (!Data.bImportChanged)
    {
        LAssetViewerLibrary::ReadImport(Data, Editor);
    }
    if (Data.AssetEditor.IsValid() && !Data.AssetEditor->HasChange())
    {
        Data.AssetEditor->Read();
    }
}

void WAssetViewerPanelWidget::DrawNothing(FVector2 Size)
{
    const WUICanvasWidget Canvas("AssetViewerPicture", Size);
    static constexpr FStringView Hint = "No preview yet.";
    Canvas.Text(FVector2(LMathLibrary::Round((Size.X - LUILibrary::MeasureText(Hint)) * 0.5f), LMathLibrary::Round(Size.Y * 0.5f)), Hint,
        LUILibrary::GetStyle().Colors.TextFaint);
}

void WAssetViewerPanelWidget::DrawFacts(FVector2 Size)
{
    LUILibrary::BeginRegion("AssetViewerFacts", Size);
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Width = LUILibrary::GetAvailableSize().X;
    const float RowHeight = LUILibrary::Scaled(LUILibrary::GetStyle().Metrics.RowHeight);

    // The type's icon in its color, then the name; the type is in the tooltip
    const MAssetTypeRegistry& AssetTypes = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes();
    const FAssetTypeDesc* const Type = AssetTypes.FindDesc(Data.Type);
    {
        const WUICanvasWidget Header("Facts.Header", FVector2(Width, RowHeight + LUILibrary::Scaled(6.0f)));
        Header.FillRect(FVector2::Zero(), Header.GetSize(), Colors.PanelHeader);
        const float Middle = Header.GetSize().Y * 0.5f;
        if (Type != nullptr)
        {
            Header.Icon(Type->Icon, FVector2(LUILibrary::Scaled(15.0f), Middle), LUILibrary::Scaled(14.0f),
                LUIStylesLibrary::GetHueColor(LUILibrary::GetStyle(), Type->Hue));
        }
        const MUIFontScope Strong(EUIFont::Strong);
        Header.Text(FVector2(LUILibrary::Scaled(28.0f), LMathLibrary::Round(Middle - LUILibrary::GetLineHeight(EUIFont::Strong) * 0.5f)),
            LAssetViewerLibrary::GetTitle(Data, Editor), Colors.Text);
    }
    LUILibrary::Tooltip(Type != nullptr ? Type->GetLabel() : Data.Type.GetText());
    LUILibrary::SetNextWidth(Width);
    (void)LUILibrary::SearchBox("Facts.Search", Data.Fields.Search, "Search properties");
    DrawSections(LAssetViewerLibrary::GetFacts(Data, Editor), Width);
    WAssetFieldsWidget Fields = WAssetFieldsWidget(Data.Fields, Width);

    if (const FImportSettings Import = LAssetFileLibrary::FindImport(Data.Meta); Import.Struct != nullptr)
    {
        DrawImport(Import, Fields);
    }
    if (Data.AssetEditor.IsValid())
    {
        // Saved once, when the value is let go
        Data.AssetEditor->DrawFields(Fields);
        if (Data.AssetEditor->HasChange() && !LUILibrary::IsFieldChanging())
        {
            WMenuListWidget::Notify(Data.AssetEditor->Save());
        }
    }
    LUILibrary::EndRegion();
}

void WAssetViewerPanelWidget::DrawImport(const FImportSettings& Import, WAssetFieldsWidget& Fields)
{
    // Saved once, when the value is let go
    Data.bImportChanged |= Fields.Draw("Import", *Import.Struct, Import.Values, FPropertyGridContext());

    if (Data.bImportChanged && !LUILibrary::IsFieldChanging())
    {
        WMenuListWidget::Notify(LAssetViewerLibrary::SaveImport(Data, Editor));
    }
}

void WAssetViewerPanelWidget::DrawSections(const TArray<FAssetFactSectionView>& Sections, float Width)
{
    // One canvas, so the rows touch: a header per section, then its rows on alternating shades
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float RowHeight = LUILibrary::Scaled(LUILibrary::GetStyle().Metrics.RowHeight);
    int32 Rows = 0;
    for (const FAssetFactSectionView& Section : Sections)
    {
        Rows += 1 + (Section.bFolded ? 0 : Section.Facts.Num());
    }
    if (Rows == 0)
    {
        LUILibrary::Text("No match.", EUITone::Faint);
        return;
    }
    WAssetFieldsWidget Fields = WAssetFieldsWidget(Data.Fields, Width);
    const WUICanvasWidget Canvas("Facts.Sections", FVector2(Width, RowHeight * static_cast<float>(Rows)));
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float TextTop = LMathLibrary::Round((RowHeight - LUILibrary::GetLineHeight(EUIFont::Text)) * 0.5f);
    const float Indent = LUILibrary::Scaled(WAssetFieldsWidget::LabelIndent);
    const float ValueLeft = LMathLibrary::Round(Width * LabelShare);
    FStringView Hovered;
    float Top = 0.0f;
    for (const FAssetFactSectionView& Section : Sections)
    {
        // The header, which a click folds or opens
        Fields.DrawHeader(Canvas, Section.Name, Top);
        Top += RowHeight;
        if (Section.bFolded)
        {
            continue;
        }
        for (int32 Index = 0; Index < Section.Facts.Num(); ++Index)
        {
            const FAssetFactView& Fact = Section.Facts[Index];
            const bool bOver = Canvas.IsHovered() && Mouse.Y >= Top && Mouse.Y < Top + RowHeight;
            const bool bUser = Fact.User.IsValid();
            Canvas.FillRect(FVector2(0.0f, Top), FVector2(Width, Top + RowHeight),
                bUser && bOver ? Colors.Hover : (Index % 2 == 0 ? Colors.Panel : Colors.RowAlt));
            if (bUser)
            {
                // An asset that uses this one: its icon in its type's color and its name; a click opens it
                if (const FAssetTypeDesc* const UserType = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Fact.UserType))
                {
                    Canvas.Icon(UserType->Icon, FVector2(Indent + LUILibrary::Scaled(6.0f), Top + RowHeight * 0.5f), LUILibrary::Scaled(13.0f),
                        LUIStylesLibrary::GetHueColor(LUILibrary::GetStyle(), UserType->Hue));
                }
                Canvas.Text(FVector2(Indent + LUILibrary::Scaled(18.0f), Top + TextTop), Fact.Value, Colors.Text);
                if (bOver && Canvas.WasClicked())
                {
                    WMenuListWidget::Notify(LContentBrowserLibrary::Open(Editor, Fact.User));
                }
            }
            else if (Fact.Label.IsEmpty())
            {
                Canvas.TextInBox(FVector2(Indent, Top + TextTop), FVector2(Width - LUILibrary::Scaled(4.0f), Top + RowHeight),
                    Fact.Value, Colors.Warning);
            }
            else
            {
                Canvas.TextInBox(FVector2(Indent, Top + TextTop),
                    FVector2(ValueLeft - LUILibrary::Scaled(4.0f), Top + RowHeight), Fact.Label, Colors.TextMuted);
                Canvas.TextInBox(FVector2(ValueLeft, Top + TextTop),
                    FVector2(Width - LUILibrary::Scaled(4.0f), Top + RowHeight), Fact.Value, Colors.Text);
            }
            if (bOver)
            {
                Hovered = !Fact.Tooltip.IsEmpty() ? FStringView(Fact.Tooltip) : (Fact.Label.IsEmpty() ? FStringView(Fact.Value) : FStringView());
            }
            Top += RowHeight;
        }
    }
    if (!Hovered.IsEmpty())
    {
        LUILibrary::Tooltip(Hovered);
    }
}

void WAssetViewerPanelWidget::DrawBar()
{
    LUILibrary::Text(LAssetViewerLibrary::GetTitle(Data, Editor));
    if (Data.AssetEditor.IsValid())
    {
        Data.AssetEditor->DrawBar();
    }

    // At the right: the Show menu of an editor that has one, then the asset's own ⋯ menu
    const bool bShowMenu = Data.AssetEditor.IsValid() && Data.AssetEditor->HasShowMenu();
    const FString ShowLabel = FString::Format("Show  {}", LUILibrary::IconText(EUIIcon::ChevronDown));
    const float MoreWidth = LUILibrary::GetButtonWidth({}, EUIIcon::Ellipsis);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(bShowMenu ? LUILibrary::GetButtonWidth(ShowLabel) + LUILibrary::Scaled(4.0f) + MoreWidth : MoreWidth);
    if (bShowMenu)
    {
        if (LUILibrary::Button(ShowLabel, EUIButton::Ghost))
        {
            LUILibrary::OpenPopupMenu("AssetViewer.Show");
        }
        LUILibrary::Tooltip("Show\nOpens a menu of what the preview draws.");
        LUILibrary::SameLine(4.0f);
    }
    if (LUILibrary::IconButton(EUIIcon::Ellipsis, "More\nShow in Content Browser, Copy Path, Show in File Manager and Open in Default App.", EUIButton::Ghost))
    {
        LUILibrary::OpenPopupMenu("AssetViewer.More");
    }
    if (LUILibrary::BeginPopupMenu("AssetViewer.Show"))
    {
        if (bShowMenu)
        {
            Data.AssetEditor->DrawShowMenu();
        }
        LUILibrary::EndPopupMenu();
    }
    if (LUILibrary::BeginPopupMenu("AssetViewer.More"))
    {
        const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
        {
            return LAssetViewerLibrary::RunAssetMenuItem(Data, Editor, Item);
        };
        const TArray<FMenuItem> Items = LAssetViewerLibrary::BuildAssetMenu(Data, Editor);
        WMenuListWidget::DrawAndRun(Items, Run);
        LUILibrary::EndPopupMenu();
    }
}

void WAssetViewerPanelWidget::Render(MRenderer& Renderer)
{
    if (Data.AssetEditor.IsValid())
    {
        Data.AssetEditor->Render(Renderer);
    }
}
