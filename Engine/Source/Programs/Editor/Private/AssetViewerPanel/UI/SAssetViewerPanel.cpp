#include "AssetViewerPanel/UI/SAssetViewerPanel.h"

#include "Application/MApplication.h"
#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "AssetEditors/UI/SAssetFields.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Common/Library/FEditorFields.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "Menus/UI/SMenuList.h"
#include "Pictures/UI/SPictures.h"
#include "Properties/Library/FProperties.h"
#include "Properties/PropertiesTypes.h"
#include "Properties/UI/SAssetPicker.h"
#include "Rendering/Library/FDebugShapes.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Rendering/MWorldRenderer.h"
#include "UI/Library/FUIStyles.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "World/FScenePlane.h"

// The facts column's width in UI pixels, and the most of the panel's width it takes
static constexpr float ColumnWidth = 300.0f;
static constexpr float MaxColumnShare = 0.45f;

// The share of the column's width the labels take
static constexpr float LabelShare = 0.44f;

SAssetViewerPanel::SAssetViewerPanel(MEditor& InEditor, const FAssetEntry& Entry)
    : Editor(InEditor), PanelId(FString::Format("Asset.{}", Entry.Id.ToString()))
{
    SeenChanges = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangeCount();
    FAssetViewer::Open(Data, Editor, Entry);
}

SAssetViewerPanel::~SAssetViewerPanel()
{
    FAssetViewer::Stop(Data, Editor);
}

FString SAssetViewerPanel::GetTitle() const
{
    const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Data.Type);
    return FString::Format("{}  {}", SUI::IconText(Type != nullptr ? Type->Icon : EUIIcon::Package), FAssetViewer::GetTitle(Data, Editor));
}

TResult<void> SAssetViewerPanel::Select(FStringView Name)
{
    return Data.AssetEditor.IsValid() ? Data.AssetEditor->Select(Name) : MakeError("This asset has no parts to choose.");
}

TResult<FString> SAssetViewerPanel::Play()
{
    return Data.AssetEditor.IsValid() ? Data.AssetEditor->Play() : MakeError("This asset does not play.");
}

void SAssetViewerPanel::Draw()
{
    // The bar, then the asset with the facts column on its right
    bFocused = SUI::IsPanelFocused();
    FAssetViewer::Refresh(Data, Editor);
    if (!Data.Asset.IsValid())
    {
        return;
    }
    ReadMissed();
    DrawBar();
    const FVector2 Room = SUI::GetAvailableSize();
    const float Column = FMath::Round(FMath::Min(SUI::Scaled(ColumnWidth), Room.X * MaxColumnShare));
    const FVector2 View = FVector2(Room.X - Column, Room.Y);
    if (Data.AssetEditor.IsValid())
    {
        Data.AssetEditor->DrawView(View);
    }
    else
    {
        DrawPicture(View);
    }
    SUI::SameLine(0.0f);
    DrawFacts(FVector2(Column, Room.Y));
}

void SAssetViewerPanel::ReadMissed()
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
        FAssetViewer::ReadImport(Data, Editor);
    }
    if (Data.AssetEditor.IsValid() && !Data.AssetEditor->HasChange())
    {
        Data.AssetEditor->Read();
    }
}

void SAssetViewerPanel::DrawPicture(FVector2 Size)
{
    const SUICanvas Canvas("AssetViewerPicture", Size);
    if (!Data.Preview.IsValid())
    {
        DrawFlat(Canvas);
        return;
    }
    FAssetViewer::BeginFrame(Data, Editor, Size, SUI::GetPixelDensity());
    bDrawn = true;
    if (Data.bShowChecker)
    {
        SPictures::DrawChecker(Canvas, FVector2::Zero(), Size);
    }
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
    (void)SUI::SearchBox("Facts.Search", Data.Fields.Search, "Search properties");
    DrawSections(FAssetViewer::GetFacts(Data, Editor), Width);
    SAssetFields Fields = SAssetFields(Data.Fields, Width);

    if (const FImportSettings Import = FAssetFile::FindImport(Data.Meta); Import.Struct != nullptr)
    {
        DrawImport(Import, Fields);
    }
    if (Data.Material.IsSet())
    {
        DrawMaterial(Fields);
    }
    if (Data.AssetEditor.IsValid())
    {
        // Saved once, when the value is let go
        Data.AssetEditor->DrawFields(Fields);
        if (Data.AssetEditor->HasChange() && !SUI::IsFieldChanging())
        {
            SMenuList::Notify(Data.AssetEditor->Save());
        }
    }
    SUI::EndRegion();
}

void SAssetViewerPanel::DrawImport(const FImportSettings& Import, SAssetFields& Fields)
{
    // Saved once, when the value is let go
    Data.bImportChanged |= Fields.Draw("Import", *Import.Struct, Import.Values, FPropertyGridContext());

    if (Data.bImportChanged && !SUI::IsFieldChanging())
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
        SUI::Tooltip(FString::Format("{}\nImports the model again at the new size.", Hint->Fix));
    }
}

void SAssetViewerPanel::DrawMaterial(SAssetFields& Fields)
{
    FPropertyGridContext Context = FEditorFields::MakeContext(Editor);
    Context.Base = &Data.MaterialBase;
    Context.bChangedOnly = Data.bChangedOnly;
    (void)SUI::Checkbox("Changed only", Data.bChangedOnly);
    SUI::Tooltip("Shows only the values this material changes from the one it is based on");
    if (Fields.Draw("Values", FReflection::GetStruct<FMaterial>(), &Data.Material.GetValue(), MoveTemp(Context)))
    {
        FAssetViewer::ChangeMaterial(Data, Editor);
    }
    if (Data.bMaterialChanged && !SUI::IsFieldChanging())
    {
        SMenuList::Notify(FAssetViewer::SaveMaterial(Data, Editor));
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
    SAssetFields Fields = SAssetFields(Data.Fields, Width);
    const SUICanvas Canvas("Facts.Sections", FVector2(Width, RowHeight * static_cast<float>(Rows)));
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float TextTop = FMath::Round((RowHeight - SUI::GetLineHeight(EUIFont::Text)) * 0.5f);
    const float Indent = SUI::Scaled(SAssetFields::LabelIndent);
    const float ValueLeft = FMath::Round(Width * LabelShare);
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
    const FVector2 Size = Canvas.GetSize();
    static constexpr FStringView Hint = "No preview yet.";
    Canvas.Text(FVector2(FMath::Round((Size.X - SUI::MeasureText(Hint)) * 0.5f), FMath::Round(Size.Y * 0.5f)), Hint,
        SUI::GetStyle().Colors.TextFaint);
}

void SAssetViewerPanel::DrawBar()
{
    SUI::Text(FAssetViewer::GetTitle(Data, Editor));
    if (Data.Material.IsSet())
    {
        DrawMaterialBar();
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
        SUI::Tooltip("Show\nOpens a menu of what the preview draws.");
        SUI::SameLine(4.0f);
    }
    if (SUI::IconButton(EUIIcon::Ellipsis, "More\nShow in Content Browser, Copy Path, Show in File Manager and Open in Default App.", EUIButton::Ghost))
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

void SAssetViewerPanel::DrawMaterialBar()
{
    SUI::SameLine(16.0f);
    int32 Shape = Data.Shape == EMaterialShape::Mesh ? IndexNone : static_cast<int32>(Data.Shape);
    static constexpr FStringView ShapeTips[] = {"Sphere\nShows the material on a sphere.", "Cube\nShows the material on a cube.",
        "Plane\nShows the material on a flat plane.", "Cylinder\nShows the material on a cylinder."};
    if (SUI::Segmented("AssetViewer.Shape", FAssetViewer::MaterialShapes, Shape, ShapeTips))
    {
        FAssetViewer::ShowOn(Data, Editor, static_cast<EMaterialShape>(Shape));
    }
    SUI::SameLine();
    // A mesh of the project to show the material on, with the one asset picker
    const FPropertyGridContext Context = FEditorFields::MakeContext(Editor);
    FPropertyPickerView Mesh = FProperties::DescribeAssetField(Data.ShapeMesh, Context);
    if (!Data.ShapeMesh.IsValid())
    {
        Mesh.Label = FString("Mesh");
    }
    Mesh.Tooltip = FString("Mesh\nPicks a mesh of the project to show the material on.");
    const TFunction<FPropertyPickerView()> GetMeshes = [this, &Context]()
    {
        return FProperties::DescribeAssets(FAssetsAssetTypes::Mesh, Data.ShapeMesh, Context, false);
    };
    const TOptional<FAssetId> Picked = SAssetPicker::Draw(
        "AssetViewer.Mesh", Mesh, GetMeshes, EUIIcon::Box, SUI::GetStyle().Colors.TypeMesh, SUI::Scaled(170.0f),
        Context.Assets, FAssetsAssetTypes::Mesh);
    if (Picked.IsSet())
    {
        FAssetViewer::ShowOn(Data, Editor, EMaterialShape::Mesh, Picked.GetValue());
    }
    SUI::SameLine(16.0f);
    const FStringView Lights[] = {"Studio", "Scene"};
    const FStringView LightTips[] = {"Studio\nLights the preview the same way for every material.", "Scene\nLights the preview with the sun and sky of the open scene."};
    int32 Light = Data.bSceneLight ? 1 : 0;
    if (SUI::Segmented("AssetViewer.Light", Lights, Light, LightTips))
    {
        Data.bSceneLight = Light == 1;
    }
}

void SAssetViewerPanel::HandleMouse(const SUICanvas& Canvas)
{
    // The mouse moves the view; F over the picture refits the mesh and runs no command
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
    if (Data.AssetEditor.IsValid())
    {
        Data.AssetEditor->Render(Renderer);
    }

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

    if (!WorldRenderer.IsValid())
    {
        MApplication& Application = Editor.GetApplication();
        WorldRenderer = MakeUnique<MWorldRenderer>(
            Application.GetSubsystem<MRenderAssets>(), Application.GetSubsystem<MAssetLoader>(), Application.GetSubsystem<MRenderer>());
    }

    // The mesh in the view mode, then its collision, sockets and box and the grid on the ground
    const FRenderViewDesc& Mode = Editor.GetApplication().GetRegistries().GetRegistry<MRenderViews>().FindMode(FViewportMenus::GetMode(Editor));
    Renderer.SetRenderTarget(Picture.Get());
    Renderer.Clear(Data.bShowChecker ? FColor::Transparent() : FRenderViews::GetBackground(Mode.Output, FAssetViewer::GetBackground()));
    Renderer.SetCamera(FCameraView());
    const FRenderFrame Frame = FAssetViewer::MakeFrame(Data, Editor, Mode, SUI::GetStyle().Colors.TextFaint);
    WorldRenderer->DrawMeshes(*Data.Preview, Frame);
    WorldRenderer->DrawDebug(Frame);
    Renderer.SetRenderTarget(nullptr);
}
