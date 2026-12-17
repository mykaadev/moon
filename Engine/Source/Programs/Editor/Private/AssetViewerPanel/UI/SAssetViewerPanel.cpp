#include "AssetViewerPanel/UI/SAssetViewerPanel.h"

#include "Application/MApplication.h"
#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Audio/FAudioAssetTypes.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "InputEditor/Library/FInputEditor.h"
#include "InputEditor/UI/SInputEditor.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "Menus/UI/SMenuList.h"
#include "Panels/FEditorPanels.h"
#include "Properties/UI/SPropertyGrid.h"
#include "Rendering/Library/FDebugShapes.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Rendering/MWorldRenderer.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "UI/Library/FUIStyles.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "World/FScenePlane.h"

// The side of a square of the checker behind a picture, in UI pixels
static constexpr float CheckerSide = 12.0f;

// The facts column's width in UI pixels, and the most of the panel's width it takes
static constexpr float ColumnWidth = 300.0f;
static constexpr float MaxColumnShare = 0.45f;

// Where a fact's label starts in UI pixels, and the share of the column's width the labels take
static constexpr float FactIndent = 24.0f;
static constexpr float LabelShare = 0.44f;

SAssetViewerPanel::SAssetViewerPanel(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    MApplication& Application = Editor.GetApplication();
    WorldRenderer = MakeUnique<MWorldRenderer>(Application.GetSubsystem<MRenderAssets>(), Application.GetSubsystem<MAssetLoader>(), Application.GetSubsystem<MRenderer>());
    FAssetViewer::Start(*this, Data, Editor);
    FUIPanelDesc Panel = FUIPanelDesc(FEditorPanels::AssetViewer, "Asset Viewer");
    Panel.Group = FUIPanelGroups::Assets;
    Panel.bMainSection = true;
    Panel.bListed = false;
    Panel.Icon = EUIIcon::Package;
    Panel.DefaultDock = EUIDock::Center;
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

SAssetViewerPanel::~SAssetViewerPanel()
{
    FAssetViewer::Stop(Data, Editor);
    Picture.Reset();
    WorldRenderer.Reset();
}

void SAssetViewerPanel::Draw()
{
    // The bar, then the picture with the facts column on its right once an asset is open
    FAssetViewer::Refresh(Data, Editor);
    DrawBar();
    const FVector2 Room = SUI::GetAvailableSize();
    const float Column = Data.Asset.IsValid() ? FMath::Round(FMath::Min(SUI::Scaled(ColumnWidth), Room.X * MaxColumnShare)) : 0.0f;
    if (Data.Input.Asset.IsValid())
    {
        SInputEditor(Editor, Data.Input).Draw(FVector2(Room.X - Column, Room.Y));
    }
    else
    {
        DrawPicture(FVector2(Room.X - Column, Room.Y));
    }
    if (Column > 0.0f)
    {
        SUI::SameLine(0.0f);
        DrawFacts(FVector2(Column, Room.Y));
    }
}

void SAssetViewerPanel::DrawPicture(FVector2 Size)
{
    const SUICanvas Canvas("AssetViewerPicture", Size);
    if (!Data.Asset.IsValid() || !Data.Preview.IsValid())
    {
        DrawFlat(Canvas);
        return;
    }
    FAssetViewer::BeginFrame(Data, Editor, Size, SUI::GetPixelDensity());
    bDrawn = true;
    if (Picture.IsValid())
    {
        Canvas.Image(Picture->GetUITextureId(), FVector2::Zero(), Size);
    }

    // The sockets' names over it
    if (FAssetViewer::FindMesh(Data, Editor).IsValid())
    {
        FDebugShapes::DrawTexts(Data.Shapes, TOptional<FCameraView>(Data.View.GetPane().View.GetCameraView()), Canvas,
            Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall));
    }
    else
    {
        Canvas.Text(FVector2(SUI::Scaled(8.0f), SUI::Scaled(6.0f)), "reading\xE2\x80\xA6", SUI::GetStyle().Colors.TextFaint);
    }
    HandleMouse(Canvas);
}

void SAssetViewerPanel::DrawFacts(FVector2 Size)
{
    SUI::BeginRegion("AssetViewerFacts", Size);
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Width = SUI::GetAvailableSize().X;
    const float RowHeight = SUI::Scaled(SUI::GetStyle().Metrics.RowHeight);

    // The type's icon in its color, then the name; the type is in the tooltip
    const MAssetTypes& AssetTypes = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes();
    const FAssetTypeDesc* const Type = AssetTypes.FindDesc(Data.Type);
    {
        const SUICanvas Header("Facts.Header", FVector2(Width, RowHeight + SUI::Scaled(6.0f)));
        Header.FillRect(FVector2::Zero(), Header.GetSize(), Colors.PanelHeader);
        const float Middle = Header.GetSize().Y * 0.5f;
        if (Type != nullptr)
        {
            Header.Icon(Type->Icon, FVector2(SUI::Scaled(15.0f), Middle), SUI::Scaled(14.0f),
                FUIStyles::GetHueColor(SUI::GetStyle(), Type->Hue));
        }
        const SUIFontScope Strong(EUIFont::Strong);
        Header.Text(FVector2(SUI::Scaled(28.0f), FMath::Round(Middle - SUI::GetLineHeight(EUIFont::Strong) * 0.5f)),
            FAssetViewer::GetTitle(Data, Editor), Colors.Text);
    }
    SUI::Tooltip(Type != nullptr ? Type->GetLabel() : Data.Type.GetText());
    SUI::SetNextWidth(Width);
    (void)SUI::SearchBox("Facts.Search", Data.Search, "Search properties");
    DrawSections(FAssetViewer::GetFacts(Data, Editor), Width);

    if (const FImportSettings Import = FAssetMetaFile::FindImport(Data.Meta); Import.Struct != nullptr)
    {
        DrawImport(Import, Width);
    }
    if (Data.Material.IsSet())
    {
        DrawMaterial(Width);
    }
    if (Data.Input.Asset.IsValid())
    {
        DrawInput(Width);
    }
    SUI::EndRegion();
}

void SAssetViewerPanel::DrawImport(const FImportSettings& Import, float Width)
{
    // Saved once, when the value is let go
    FPropertyGridContext Context;
    Context.Search = Data.Search;
    Data.bImportChanged |= DrawFields("Import", *Import.Struct, Import.Values, Context, Width);
    if (Data.bImportChanged && !SUI::IsAnyItemActive())
    {
        SMenuList::Notify(FAssetViewer::SaveImport(Data, Editor));
    }
    if (const TOptional<FAssetSizeHintView> Hint = FAssetViewer::FindSizeHint(Data, Editor); Hint.IsSet())
    {
        SUI::Text(Hint->Text, EUITone::Warning);
        if (SUI::Button(Hint->Fix))
        {
            SMenuList::Notify(FAssetViewer::ScaleImport(Data, Editor, Hint->Factor));
        }
    }
}

void SAssetViewerPanel::DrawMaterial(float Width)
{
    FPropertyGridContext Context;
    Context.Assets = &Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    Context.DescribeAsset = [this](const FAssetEntry& Asset)
    {
        return FAssetThumbnails::Describe(Editor, Asset);
    };
    Context.Search = Data.Search;
    Context.Base = &Data.MaterialBase;
    Context.OnBrowseAsset = [this](const FAssetId& Asset)
    {
        (void)Editor.RunCommand("content.browse", MCommandArguments().SetArgument("asset", Asset.ToString()));
    };
    if (DrawFields("Values", FReflection::GetStruct<FMaterial>(), &Data.Material.GetValue(), Context, Width))
    {
        FAssetViewer::ChangeMaterial(Data, Editor);
    }
    if (Data.bMaterialChanged && !SUI::IsAnyItemActive())
    {
        SMenuList::Notify(FAssetViewer::SaveMaterial(Data, Editor));
    }
}

void SAssetViewerPanel::DrawInput(float Width)
{
    // The options of what is chosen in the lists, each part on its own
    FPropertyGridContext Context;
    Context.Search = Data.Search;
    if (FInputContextDesc* const Chosen = FInputEditor::FindContext(Data.Input))
    {
        Data.Input.bChanged |= DrawFields("Context", FReflection::GetStruct<FInputContextDesc>(), Chosen, Context, Width);
    }
    if (FInputActionDesc* const Chosen = FInputEditor::FindAction(Data.Input))
    {
        Data.Input.bChanged |= DrawFields("Action", FReflection::GetStruct<FInputActionDesc>(), Chosen, Context, Width);
    }
    if (FInputBinding* const Chosen = FInputEditor::FindKey(Data.Input))
    {
        Context.HiddenProperty = "Input";
        Data.Input.bChanged |= DrawFields("Key", FReflection::GetStruct<FInputBinding>(), Chosen, Context, Width);
    }
    if (Data.Input.bChanged && !SUI::IsAnyItemActive())
    {
        SMenuList::Notify(FInputEditor::Save(Data.Input, Editor, FString::Format("Change {}", FAssetViewer::GetTitle(Data, Editor))));
    }
}

bool SAssetViewerPanel::DrawFields(
    FStringView Name, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, float Width)
{
    const bool bFolded = Data.Search.IsEmpty() && Data.Folded.Contains(FString(Name));
    {
        const SUICanvas Header(FString::Format("Facts.{}Header", Name), FVector2(Width, SUI::Scaled(SUI::GetStyle().Metrics.RowHeight)));
        DrawSectionHeader(Header, Name, bFolded, 0.0f, Width);
    }
    const SUIDisabledScope Disabled(!FAssetViewer::CanChange(Data, Editor));
    return !bFolded && SPropertyGrid::Draw(FString::Format("Facts.{}", Name), Struct, Object, Context);
}

void SAssetViewerPanel::DrawSectionHeader(const SUICanvas& Canvas, FStringView Name, bool bFolded, float Top, float Width)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float RowHeight = SUI::Scaled(SUI::GetStyle().Metrics.RowHeight);
    const FVector2 Mouse = Canvas.GetMousePosition();
    const bool bOver = Canvas.IsHovered() && Mouse.Y >= Top && Mouse.Y < Top + RowHeight;
    Canvas.FillRect(FVector2(0.0f, Top), FVector2(Width, Top + RowHeight), bOver ? Colors.Hover : Colors.Section);
    Canvas.Icon(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, FVector2(SUI::Scaled(12.0f), Top + RowHeight * 0.5f),
        SUI::Scaled(10.0f), Colors.TextFaint);
    {
        const SUIFontScope Strong(EUIFont::Strong);
        Canvas.Text(FVector2(SUI::Scaled(FactIndent), Top + FMath::Round((RowHeight - SUI::GetLineHeight(EUIFont::Text)) * 0.5f)),
            Name, Colors.Text);
    }
    if (bOver && Canvas.WasClicked())
    {
        FAssetViewer::ToggleFolded(Data, Name);
    }
}

void SAssetViewerPanel::DrawSections(const TArray<FAssetFactSectionView>& Sections, float Width)
{
    // One canvas, so the rows touch: a header per section, then its rows on alternating shades
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float RowHeight = SUI::Scaled(SUI::GetStyle().Metrics.RowHeight);
    int32 Rows = 0;
    for (const FAssetFactSectionView& Section : Sections)
    {
        Rows += 1 + (Section.bFolded ? 0 : Section.Facts.Num());
    }
    if (Rows == 0)
    {
        SUI::Text("No match.", EUITone::Faint);
        return;
    }
    const SUICanvas Canvas("Facts.Sections", FVector2(Width, RowHeight * static_cast<float>(Rows)));
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float TextTop = FMath::Round((RowHeight - SUI::GetLineHeight(EUIFont::Text)) * 0.5f);
    const float Indent = SUI::Scaled(FactIndent);
    const float ValueLeft = FMath::Round(Width * LabelShare);
    FStringView Hovered;
    float Top = 0.0f;
    for (const FAssetFactSectionView& Section : Sections)
    {
        // The header, which a click folds or opens
        DrawSectionHeader(Canvas, Section.Name, Section.bFolded, Top, Width);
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
                    Canvas.Icon(UserType->Icon, FVector2(Indent + SUI::Scaled(6.0f), Top + RowHeight * 0.5f), SUI::Scaled(13.0f),
                        FUIStyles::GetHueColor(SUI::GetStyle(), UserType->Hue));
                }
                Canvas.Text(FVector2(Indent + SUI::Scaled(18.0f), Top + TextTop), Fact.Value, Colors.Text);
                if (bOver && Canvas.WasClicked())
                {
                    SMenuList::Notify(FContentBrowser::Open(Editor, Fact.User));
                }
            }
            else if (Fact.Label.IsEmpty())
            {
                Canvas.TextInBox(FVector2(Indent, Top + TextTop), FVector2(Width - SUI::Scaled(4.0f), Top + RowHeight),
                    Fact.Value, Colors.Warning);
            }
            else
            {
                Canvas.TextInBox(FVector2(Indent, Top + TextTop),
                    FVector2(ValueLeft - SUI::Scaled(4.0f), Top + RowHeight), Fact.Label, Colors.TextMuted);
                Canvas.TextInBox(FVector2(ValueLeft, Top + TextTop),
                    FVector2(Width - SUI::Scaled(4.0f), Top + RowHeight), Fact.Value, Colors.Text);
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
        SUI::Tooltip(Hovered);
    }
}

void SAssetViewerPanel::DrawFlat(const SUICanvas& Canvas)
{
    // A texture's picture fitted in the middle, else one line saying what there is to do
    const FVector2 Size = Canvas.GetSize();
    const TSharedPtr<MTexture> Shown = FAssetViewer::FindPicture(Data, Editor);
    if (Shown.IsValid() && Shown->GetSize().X > 0.0f && Shown->GetSize().Y > 0.0f)
    {
        const float Margin = SUI::Scaled(16.0f);
        const float Scale = FMath::Min((Size.X - Margin * 2.0f) / Shown->GetSize().X, (Size.Y - Margin * 2.0f) / Shown->GetSize().Y);
        const FVector2 Fitted = Shown->GetSize() * FMath::Max(Scale, 0.0f);
        const FVector2 At = FVector2(FMath::Round((Size.X - Fitted.X) * 0.5f), FMath::Round((Size.Y - Fitted.Y) * 0.5f));
        DrawChecker(Canvas, At, At + Fitted);
        Canvas.SetSharpPixels(Shown->HasSharpPixels());
        Canvas.Image(Shown->GetUITextureId(), At, At + Fitted);
        Canvas.SetSharpPixels(false);
        return;
    }
    const FStringView Hint = !Data.Asset.IsValid() ? FStringView("Double-click an asset in the Content Browser to open it.")
                                                   : (Data.Type == FAudioAssetTypes::Sound ? FStringView("Press Play to hear it.") : FStringView("No preview yet."));
    Canvas.Text(FVector2(FMath::Round((Size.X - SUI::MeasureText(Hint)) * 0.5f), FMath::Round(Size.Y * 0.5f)), Hint,
        SUI::GetStyle().Colors.TextFaint);
}

void SAssetViewerPanel::DrawChecker(const SUICanvas& Canvas, FVector2 Min, FVector2 Max)
{
    // Squares of two shades, so see-through parts of a picture show
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Side = SUI::Scaled(CheckerSide);
    for (float Y = Min.Y; Y < Max.Y; Y += Side)
    {
        for (float X = Min.X; X < Max.X; X += Side)
        {
            const bool bLight = static_cast<int32>((X - Min.X) / Side + (Y - Min.Y) / Side) % 2 == 0;
            Canvas.FillRect(FVector2(X, Y), FVector2(FMath::Min(X + Side, Max.X), FMath::Min(Y + Side, Max.Y)),
                bLight ? Colors.Chrome : Colors.Base);
        }
    }
}

void SAssetViewerPanel::DrawBar()
{
    const FString Title = FAssetViewer::GetTitle(Data, Editor);
    SUI::Text(Title.IsEmpty() ? FStringView("No asset") : FStringView(Title), Title.IsEmpty() ? EUITone::Faint : EUITone::Normal);
    if (Data.Type == FAudioAssetTypes::Sound && Data.Asset.IsValid())
    {
        SUI::SameLine();
        if (SUI::Button("Play", EUIButton::Ghost))
        {
            SMenuList::Notify(FAssetViewer::PlaySound(Data, Editor));
        }
        SUI::Tooltip("Plays the sound once");
    }
    if (!Data.Asset.IsValid())
    {
        return;
    }

    // At the right: the Show menu of a mesh or a material, then the asset's own ⋯ menu
    const bool bShowMenu = Data.Preview.IsValid();
    const FString ShowLabel = FString::Format("Show  {}", SUI::IconText(EUIIcon::ChevronDown));
    const float MoreWidth = SUI::GetButtonWidth({}, EUIIcon::Ellipsis);
    SUI::SameLine();
    SUI::AlignRight(bShowMenu ? SUI::GetButtonWidth(ShowLabel) + SUI::Scaled(4.0f) + MoreWidth : MoreWidth);
    if (bShowMenu)
    {
        if (SUI::Button(ShowLabel, EUIButton::Ghost))
        {
            SUI::OpenPopupMenu("AssetViewer.Show");
        }
        SUI::SameLine(4.0f);
    }
    if (SUI::IconButton(EUIIcon::Ellipsis, "More\nBrowse to Asset, Copy Path, Show in File Manager and Open in Default App.", EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("AssetViewer.More");
    }
    if (SUI::BeginPopupMenu("AssetViewer.Show"))
    {
        const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
        {
            return FAssetViewer::RunMenuItem(Data, Editor, Item);
        };
        const TArray<FMenuItem> Items = FAssetViewer::BuildShowMenu(Data, Editor);
        SMenuList::DrawAndRun(Items, Run);
        SUI::EndPopupMenu();
    }
    if (SUI::BeginPopupMenu("AssetViewer.More"))
    {
        const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
        {
            return FAssetViewer::RunAssetMenuItem(Data, Editor, Item);
        };
        const TArray<FMenuItem> Items = FAssetViewer::BuildAssetMenu(Data, Editor);
        SMenuList::DrawAndRun(Items, Run);
        SUI::EndPopupMenu();
    }
}

void SAssetViewerPanel::HandleMouse(const SUICanvas& Canvas)
{
    // The mouse moves the view, the left button orbiting without Alt. F over the picture fits the mesh again and runs no command
    FViewportInput Input = FViewportNavigation::ReadInput(Canvas, Editor);
    Input.bAlt = true;
    if (Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle)
    {
        SUI::HoldShortcuts();
    }
    if (Canvas.IsHovered())
    {
        SUI::HoldShortcut("F");
    }
    FAssetViewer::HandleInput(Data, Editor, Input, Canvas.IsHovered() && SUI::IsShortcutPressed("F"));
    FViewportNavigation::HoldMouse(Data.View, Editor, Input);
}

void SAssetViewerPanel::Render(MRenderer& Renderer)
{
    // Only while the panel shows
    if (!bDrawn)
    {
        return;
    }
    bDrawn = false;
    const FVector2 PictureSize = FVector2(FMath::Floor(Data.View.GetPane().PictureSize.X), FMath::Floor(Data.View.GetPane().PictureSize.Y));
    if (PictureSize.X < 1.0f || PictureSize.Y < 1.0f || !Data.Preview.IsValid())
    {
        return;
    }
    if (!Renderer.FitRenderTarget(Picture, PictureSize))
    {
        return;
    }

    // The mesh in the view mode, then its collision, sockets and box and the grid on the ground
    const FRenderViewDesc& Mode = Editor.GetApplication().GetRegistries().GetRegistry<MRenderViews>().FindMode(FViewportMenus::GetMode(Editor));
    Renderer.SetRenderTarget(Picture.Get());
    Renderer.Clear(FRenderViews::GetBackground(Mode.Output, FAssetViewer::GetBackground()));
    Renderer.SetCamera(FCameraView());
    const FRenderFrame Frame = FAssetViewer::MakeFrame(Data, Mode, SUI::GetStyle().Colors.TextFaint);
    WorldRenderer->DrawMeshes(*Data.Preview, Frame);
    WorldRenderer->DrawDebug(Frame);
    Renderer.SetRenderTarget(nullptr);
}
