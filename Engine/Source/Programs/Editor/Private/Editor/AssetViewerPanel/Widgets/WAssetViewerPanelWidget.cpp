#include "Editor/AssetViewerPanel/Widgets/WAssetViewerPanelWidget.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.h"
#include "Editor/AssetViewerPanel/Libraries/LMaterialGraphViewLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportNavigationLibrary.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Pictures/Widgets/WPicturesWidget.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "EditorFramework/Properties/Widgets/WAssetPickerWidget.h"
#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LDebugShapesLibrary.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Objects/MWorldRenderer.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Types/FScenePlane.h"

// The facts column's width in UI pixels, and the most of the panel's width it takes
static constexpr float ColumnWidth = 300.0f;
static constexpr float MaxColumnShare = 0.45f;

// The least width of the picture beside a graph, in UI pixels
static constexpr float LeastPicture = 160.0f;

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
    if (MGraphAssetEditor* const Graph = LMaterialGraphViewLibrary::GetShown(Data))
    {
        // What the nodes make beside them
        const float Scale = LUILibrary::Scaled(1.0f);
        const float Most = LMathLibrary::Max(View.X * 0.6f, LeastPicture * Scale);
        float Width = LMathLibrary::Round(LMathLibrary::Clamp(Data.PictureWidth * Scale, LeastPicture * Scale, Most));
        DrawPicture(FVector2(Width, View.Y));
        LUILibrary::SameLine(0.0f);
        (void)LUILibrary::Splitter("AssetViewer.PictureWidth", Width, LeastPicture * Scale, Most, View.Y);
        Data.PictureWidth = Width / Scale;
        LUILibrary::SameLine(0.0f);
        Graph->DrawView(FVector2(LUILibrary::GetAvailableSize().X - Column, View.Y));
    }
    else if (Data.AssetEditor.IsValid())
    {
        Data.AssetEditor->DrawView(View);
    }
    else
    {
        DrawPicture(View);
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

void WAssetViewerPanelWidget::DrawPicture(FVector2 Size)
{
    const WUICanvasWidget Canvas("AssetViewerPicture", Size);
    if (!Data.Preview.IsValid())
    {
        DrawFlat(Canvas);
        return;
    }
    LAssetViewerLibrary::BeginFrame(Data, Editor, Size, LUILibrary::GetPixelDensity());
    bDrawn = true;
    if (Data.bShowChecker)
    {
        WPicturesWidget::DrawChecker(Canvas, FVector2::Zero(), Size);
    }
    if (Picture.IsValid())
    {
        Canvas.Image(Picture->GetUITextureId(), FVector2::Zero(), Size);
    }

    // The sockets' names over it
    if (LAssetViewerLibrary::FindMesh(Data, Editor).IsValid())
    {
        LDebugShapesLibrary::DrawTexts(Data.Shapes, TOptional<FCameraView>(Data.View.GetPane().View.GetCameraView()), Canvas,
            Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall));
    }
    else
    {
        Canvas.Text(FVector2(LUILibrary::Scaled(8.0f), LUILibrary::Scaled(6.0f)), "reading\xE2\x80\xA6", LUILibrary::GetStyle().Colors.TextFaint);
    }
    HandleMouse(Canvas);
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
    if (Data.bShowGraph && Data.GraphEditor.IsValid())
    {
        DrawEditorFields(*Data.GraphEditor, Fields);
    }
    else if (Data.Material.IsSet())
    {
        DrawMaterial(Fields);
    }
    if (Data.AssetEditor.IsValid())
    {
        DrawEditorFields(*Data.AssetEditor, Fields);
    }
    LUILibrary::EndRegion();
}

void WAssetViewerPanelWidget::DrawEditorFields(MAssetEditor& Shown, WAssetFieldsWidget& Fields)
{
    // Saved once, when the value is let go
    Shown.DrawFields(Fields);
    if (Shown.HasChange() && !LUILibrary::IsFieldChanging())
    {
        WMenuListWidget::Notify(Shown.Save());
    }
}

void WAssetViewerPanelWidget::DrawImport(const FImportSettings& Import, WAssetFieldsWidget& Fields)
{
    // Saved once, when the value is let go
    Data.bImportChanged |= Fields.Draw("Import", *Import.Struct, Import.Values, FPropertyGridContext());

    if (Data.bImportChanged && !LUILibrary::IsFieldChanging())
    {
        WMenuListWidget::Notify(LAssetViewerLibrary::SaveImport(Data, Editor));
    }
    if (const TOptional<FAssetSizeHintView> Hint = LAssetViewerLibrary::FindSizeHint(Data, Editor); Hint.IsSet())
    {
        LUILibrary::Text(Hint->Text, EUITone::Warning);
        if (LUILibrary::Button(Hint->Fix))
        {
            WMenuListWidget::Notify(LAssetViewerLibrary::ScaleImport(Data, Editor, Hint->Factor));
        }
        LUILibrary::Tooltip(FString::Format("{}\nImports the model again at the new size.", Hint->Fix));
    }
}

void WAssetViewerPanelWidget::DrawMaterial(WAssetFieldsWidget& Fields)
{
    FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    Context.Base = &Data.MaterialBase;
    Context.bChangedOnly = Data.bChangedOnly;
    (void)LUILibrary::Checkbox("Changed only", Data.bChangedOnly);
    LUILibrary::Tooltip("Shows only the values this material changes from the one it is based on");
    bool bChanged = false;
    if (LMaterialGraphViewLibrary::HasGraph(Data))
    {
        // The graph has taken the place of these
        for (const FStringView Hidden : {"Color", "Metallic", "Roughness", "NormalMap", "NormalStrength", "OrmMap", "Emissive", "EmissiveStrength", "LineColor", "Square"})
        {
            Context.HiddenProperties.Add(Hidden);
        }
        if (!Data.Material->bCutOut)
        {
            Context.HiddenProperties.Add("ColorMap");
            Context.HiddenProperties.Add("Tiling");
        }
        bChanged = DrawGraphValues(Fields, Context, LUILibrary::GetAvailableSize().X);
    }
    Context.HiddenProperties.Add("Values");
    bChanged |= Fields.Draw("Values", LReflectionLibrary::GetStruct<FMaterial>(), &Data.Material.GetValue(), MoveTemp(Context));
    if (bChanged)
    {
        LAssetViewerLibrary::ChangeMaterial(Data, Editor);
    }
    if (Data.bMaterialChanged && !LUILibrary::IsFieldChanging())
    {
        WMenuListWidget::Notify(LAssetViewerLibrary::SaveMaterial(Data, Editor));
    }
}

bool WAssetViewerPanelWidget::DrawGraphValues(WAssetFieldsWidget& Fields, const FPropertyGridContext& Context, float Width)
{
    static constexpr FStringView Section = "Graph Values";
    {
        const WUICanvasWidget Header("Facts.GraphValuesHeader", FVector2(Width, LUILibrary::Scaled(LUILibrary::GetStyle().Metrics.RowHeight)));
        Fields.DrawHeader(Header, Section, 0.0f);
    }
    if (WAssetFieldsWidget::IsFolded(Data.Fields, Section))
    {
        return false;
    }

    // One row for each, called what the graph calls it
    TArray<FPropertyRowView> Rows;
    for (int32 Index = 0; Index < Data.GraphValues.Num(); ++Index)
    {
        FMaterialValue& Value = Data.GraphValues[Index];
        FPropertyGridContext Own = Context;
        Own.HiddenProperties.Clear();
        Own.Base = &Data.GraphDefaults[Index];
        const FStringView Kinds[] = {"Number", "Color", "Image"};
        TOptional<FPropertyRowView> Row = LPropertiesLibrary::BuildRow(
            FString::Format("GraphValues.{}", Value.Name), LReflectionLibrary::GetStruct<FMaterialValue>(), &Value, Kinds[static_cast<int32>(Value.Kind)], Own);
        if (Row.IsSet() && LTextSearchLibrary::Matches(Data.Fields.Search, {Value.Name}))
        {
            Row->Label = Value.Name;
            Row->Tooltip = "A value of the graph, by the name that it has there";
            Rows.Add(MoveTemp(*Row));
        }
    }
    const MUIDisabledScope Disabled(Data.Fields.bReadOnly);
    if (Rows.IsEmpty() || !WPropertyGridWidget::DrawRows("Facts.GraphValues", Rows, Context))
    {
        return false;
    }
    LMaterialGraphViewLibrary::KeepValues(Data);
    return true;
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

void WAssetViewerPanelWidget::DrawFlat(const WUICanvasWidget& Canvas)
{
    const FVector2 Size = Canvas.GetSize();
    static constexpr FStringView Hint = "No preview yet.";
    Canvas.Text(FVector2(LMathLibrary::Round((Size.X - LUILibrary::MeasureText(Hint)) * 0.5f), LMathLibrary::Round(Size.Y * 0.5f)), Hint,
        LUILibrary::GetStyle().Colors.TextFaint);
}

void WAssetViewerPanelWidget::DrawBar()
{
    LUILibrary::Text(LAssetViewerLibrary::GetTitle(Data, Editor));
    if (Data.Material.IsSet())
    {
        DrawGraphSwitch();
    }
    if (LMaterialGraphViewLibrary::IsSurface(Data.Type))
    {
        DrawMaterialBar();
    }

    // At the right: the Show menu of a mesh or a material, then the asset's own ⋯ menu
    const bool bShowMenu = Data.Preview.IsValid();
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
        const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
        {
            return LAssetViewerLibrary::RunMenuItem(Data, Editor, Item);
        };
        const TArray<FMenuItem> Items = LAssetViewerLibrary::BuildShowMenu(Data, Editor);
        WMenuListWidget::DrawAndRun(Items, Run);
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

void WAssetViewerPanelWidget::DrawGraphSwitch()
{
    LUILibrary::SameLine(16.0f);
    const bool bGraph = LMaterialGraphViewLibrary::HasGraph(Data);
    const MUIDisabledScope Disabled(!bGraph && (Data.Fields.bReadOnly || Data.Material->Kind != EMaterialKind::Solid));
    static constexpr FStringView Names[] = {"Simple", "Graph"};
    const FStringView Tips[] = {"Simple\nShows the values of the material.",
        bGraph ? FStringView("Graph\nShows the nodes that the material is made of.")
               : FStringView("Graph\nMakes the material of nodes. It keeps its look, and you go on from there.")};
    int32 Chosen = Data.bShowGraph ? 1 : 0;
    if (LUILibrary::Segmented("AssetViewer.Graph", Names, Chosen, Tips))
    {
        const TResult<FString> Shown = LMaterialGraphViewLibrary::Show(Data, Editor, Chosen == 1);
        if (Shown.IsError() || !Shown->IsEmpty())
        {
            WMenuListWidget::Notify(Shown);
        }
    }
}

void WAssetViewerPanelWidget::DrawMaterialBar()
{
    LUILibrary::SameLine(16.0f);
    int32 Shape = Data.Shape == EMaterialShape::Mesh ? IndexNone : static_cast<int32>(Data.Shape);
    static constexpr FStringView ShapeTips[] = {"Sphere\nShows the material on a sphere.", "Cube\nShows the material on a cube.",
        "Plane\nShows the material on a flat plane.", "Cylinder\nShows the material on a cylinder."};
    if (LUILibrary::Segmented("AssetViewer.Shape", LAssetViewerLibrary::MaterialShapes, Shape, ShapeTips))
    {
        LAssetViewerLibrary::ShowOn(Data, Editor, static_cast<EMaterialShape>(Shape));
    }
    LUILibrary::SameLine();
    // A mesh of the project to show the material on, with the one asset picker
    const FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    FPropertyPickerView Mesh = LPropertiesLibrary::DescribeAssetField(Data.ShapeMesh, Context);
    if (!Data.ShapeMesh.IsValid())
    {
        Mesh.Label = FString("Mesh");
    }
    Mesh.Tooltip = FString("Mesh\nPicks a mesh of the project to show the material on.");
    const TFunction<FPropertyPickerView()> GetMeshes = [this, &Context]()
    {
        return LPropertiesLibrary::DescribeAssets(FAssetsAssetTypes::Mesh, Data.ShapeMesh, Context, false);
    };
    const TOptional<FAssetId> Picked = WAssetPickerWidget::Draw(
        "AssetViewer.Mesh", Mesh, GetMeshes, EUIIcon::Box, LUILibrary::GetStyle().Colors.TypeMesh, LUILibrary::Scaled(170.0f),
        Context.Assets, FAssetsAssetTypes::Mesh);
    if (Picked.IsSet())
    {
        LAssetViewerLibrary::ShowOn(Data, Editor, EMaterialShape::Mesh, Picked.GetValue());
    }
    LUILibrary::SameLine(16.0f);
    const FStringView Lights[] = {"Studio", "Scene"};
    const FStringView LightTips[] = {"Studio\nLights the preview the same way for every material.", "Scene\nLights the preview with the sun and sky of the open scene."};
    int32 Light = Data.bSceneLight ? 1 : 0;
    if (LUILibrary::Segmented("AssetViewer.Light", Lights, Light, LightTips))
    {
        Data.bSceneLight = Light == 1;
    }
}

void WAssetViewerPanelWidget::HandleMouse(const WUICanvasWidget& Canvas)
{
    // The mouse moves the view; F over the picture refits the mesh and runs no command
    FViewportInput Input = LViewportNavigationLibrary::ReadInput(Canvas, Editor);
    Input.bAlt = true;
    if (Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle)
    {
        LUILibrary::HoldShortcuts();
    }
    if (Canvas.IsHovered())
    {
        LUILibrary::HoldShortcut("F");
    }
    LAssetViewerLibrary::HandleInput(Data, Editor, Input, Canvas.IsHovered() && LUILibrary::IsShortcutPressed("F"));
    LViewportNavigationLibrary::HoldMouse(Data.View, Editor, Input);
}

void WAssetViewerPanelWidget::Render(MRenderer& Renderer)
{
    if (Data.AssetEditor.IsValid())
    {
        Data.AssetEditor->Render(Renderer);
    }
    if (Data.GraphEditor.IsValid())
    {
        Data.GraphEditor->Render(Renderer);
    }

    // Only while the panel shows
    if (!bDrawn)
    {
        return;
    }
    bDrawn = false;
    const FVector2 PictureSize = FVector2(LMathLibrary::Floor(Data.View.GetPane().PictureSize.X), LMathLibrary::Floor(Data.View.GetPane().PictureSize.Y));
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
            Application.GetSubsystem<SRenderAssetsSubsystem>(), Application.GetSubsystem<MAssetLoader>(), Application.GetSubsystem<MRenderer>());
    }

    // The mesh in the view mode, then its collision, sockets and box and the grid on the ground
    const FRenderViewDesc& Mode = Editor.GetApplication().GetRegistries().GetRegistry<MRenderViewRegistry>().FindMode(LViewportMenusLibrary::GetMode(Editor));
    Renderer.SetRenderTarget(Picture.Get());
    Renderer.Clear(Data.bShowChecker ? FColor::Transparent() : LRenderViewsLibrary::GetBackground(Mode.Output, LAssetViewerLibrary::GetBackground()));
    Renderer.SetCamera(FCameraView());
    const FRenderFrame Frame = LAssetViewerLibrary::MakeFrame(Data, Editor, Mode, LUILibrary::GetStyle().Colors.TextFaint);
    WorldRenderer->DrawMeshes(*Data.Preview, Frame);
    WorldRenderer->DrawDebug(Frame);
    Renderer.SetRenderTarget(nullptr);
}
