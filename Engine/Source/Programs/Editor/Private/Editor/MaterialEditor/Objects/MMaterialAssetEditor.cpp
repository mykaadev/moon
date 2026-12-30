#include "Editor/MaterialEditor/Objects/MMaterialAssetEditor.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/MaterialEditor/Libraries/LMaterialFilesLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "EditorFramework/Properties/Widgets/WAssetPickerWidget.h"
#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"
#include "Rendering/MaterialGraphs/Libraries/LMaterialGraphsLibrary.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The least width of the picture beside a graph, in UI pixels, and the most of the tab that it takes
static constexpr float LeastPicture = 160.0f;
static constexpr float MostPictureShare = 0.6f;

// Half the size of the shapes a material is shown on, in centimeters
static constexpr float ShapeRadius = 100.0f;

// The name of each shape made in code, in the order of EMaterialShape
static constexpr FStringView ShapeNames[] = {"Sphere", "Cube", "Plane", "Cylinder"};
static_assert(GetArrayCount(ShapeNames) == static_cast<int32>(EMaterialShape::Mesh));

MMaterialAssetEditor::MMaterialAssetEditor(MEditor& InEditor, FAssetId InAsset)
    : Editor(InEditor)
    , Asset(InAsset)
    , Model(InEditor, true)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Asset);
    bGraphAsset = Entry != nullptr && Entry->Type == FMaterialGraph::AssetType;
    if (bGraphAsset)
    {
        Graph = MakeUnique<MGraphAssetEditor>(Editor, Asset);
    }
    ReadValues();
    ShowOn(EMaterialShape::Sphere);
}

MMaterialAssetEditor::~MMaterialAssetEditor()
{
    if (Graph.IsValid() && Graph->HasChange())
    {
        (void)Graph->Save();
    }
}

void MMaterialAssetEditor::Read()
{
    // Undo writes the file too, and what it says shows at once
    ReadValues();
    if (Material.IsSet())
    {
        Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().ShowMaterial(Asset, *Material);
    }
    if (Graph.IsValid())
    {
        Graph->Read();
    }
}

bool MMaterialAssetEditor::HasChange() const
{
    return bChanged || (Graph.IsValid() && Graph->HasChange());
}

TResult<FString> MMaterialAssetEditor::Save()
{
    if (bChanged)
    {
        return SaveValues();
    }
    return Graph.IsValid() ? Graph->Save() : TResult<FString>(FString());
}

TResult<void> MMaterialAssetEditor::Select(FStringView Name)
{
    return Graph.IsValid() ? Graph->Select(Name) : MAssetEditor::Select(Name);
}

void MMaterialAssetEditor::ReadValues()
{
    Material.Reset();
    Base = FMaterial();
    bChanged = false;
    ReadAt = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().GetReloads();
    if (bGraphAsset)
    {
        return;
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Text = Registry.LoadText(Asset, FAssetsAssetTypes::Material);
    FMaterial Own;
    if (Text.IsError() || LMaterialsLibrary::Read(Own, Text.GetValue(), {}).IsError())
    {
        return;
    }
    Material = Own;
    const TResult<FMaterial> From = Own.BasedOn.IsValid() ? LMaterialsLibrary::Load(Registry, Own.BasedOn) : TResult<FMaterial>(FMaterial());
    const TResult<FMaterial> Whole = LMaterialsLibrary::Load(Registry, Asset);
    if (From.IsOk() && Whole.IsOk())
    {
        Material = Whole.GetValue();
        Base = From.GetValue();
        Base.BasedOn = {};
    }
}

TResult<FString> MMaterialAssetEditor::SaveValues()
{
    if (!Material.IsSet())
    {
        return MakeError("Only a material has these values.");
    }
    const TResult<void> Saved = LMaterialFilesLibrary::Write(Editor, Asset, Material.GetValue(), Base);
    ReadValues();
    if (Saved.IsError())
    {
        // The picture shows what the file still says
        if (Material.IsSet())
        {
            Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().ShowMaterial(Asset, Material.GetValue());
        }
        return Saved.GetError();
    }
    return FString::Format("Saved {}.", GetName());
}

void MMaterialAssetEditor::Update()
{
    // The one it is based on may have changed, or an image
    if (!bChanged && ReadAt != Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().GetReloads())
    {
        ReadValues();
    }
    FollowGraph();
}

void MMaterialAssetEditor::FollowGraph()
{
    // A material names its graph, which can become another one or none
    if (!bGraphAsset)
    {
        const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
        const FAssetId Named = HasGraph() && Registry.FindAsset(Material->Graph) != nullptr ? Material->Graph : FAssetId();
        if (Graph.IsValid() && Graph->GetAsset() != Named)
        {
            if (Graph->HasChange())
            {
                (void)Graph->Save();
            }
            Graph = Named.IsValid() ? MakeUnique<MGraphAssetEditor>(Editor, Named) : TUniquePtr<MGraphAssetEditor>();
        }
        if (Graph.IsValid() && !Graph->HasChange() && Registry.GetChangedAssets().Contains(Named))
        {
            Graph->Read();
        }
        ReadGraphValues();
    }

    // The picture follows a value of the graph while it is dragged, and once more when that ends
    if (!Graph.IsValid() || (!Graph->HasChange() && !bGraphChanging))
    {
        return;
    }
    bGraphChanging = Graph->HasChange();
    if (const void* const Values = Graph->GetGraph())
    {
        Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().ShowGraph(Graph->GetAsset(), *static_cast<const FMaterialGraph*>(Values));
    }
}

TResult<FString> MMaterialAssetEditor::ShowGraph(bool bGraph)
{
    if (HasChange())
    {
        ENGINE_RETURN_IF_ERROR(Save());
    }
    if (!bGraph)
    {
        Graph.Reset();
        return FString();
    }
    FString Message;
    if (!Material->Graph.IsValid())
    {
        TResult<FString> Made = LMaterialFilesLibrary::MakeGraph(Editor, Asset);
        ENGINE_RETURN_IF_ERROR(Made);
        Message = Made.StealValue();
        ReadValues();
    }
    if (HasGraph())
    {
        Graph = MakeUnique<MGraphAssetEditor>(Editor, Material->Graph);
    }
    FollowGraph();
    return Message;
}

bool MMaterialAssetEditor::HasGraph() const
{
    return Material.IsSet() && Material->Graph.IsValid() && LMaterialsLibrary::GetRules(Material->Kind).bGraphs;
}

FString MMaterialAssetEditor::GetName() const
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Asset);
    return Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString();
}

void MMaterialAssetEditor::ReadGraphValues()
{
    GraphValues.Clear();
    GraphDefaults.Clear();
    if (HasGraph())
    {
        const FMaterialCode& Code = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().GetGraphCode(Material->Graph);
        GraphValues = LMaterialGraphsLibrary::GetValues(Code, Material->Values);
        const bool bBaseHasGraph = Base.Graph == Material->Graph;
        GraphDefaults = LMaterialGraphsLibrary::GetValues(Code, bBaseHasGraph ? TArrayView<const FMaterialValue>(Base.Values) : TArrayView<const FMaterialValue>());
    }
}

void MMaterialAssetEditor::KeepGraphValues()
{
    Material->Values.Clear();
    for (int32 Index = 0; Index < GraphValues.Num(); ++Index)
    {
        if (!(GraphValues[Index] == GraphDefaults[Index]))
        {
            Material->Values.Add(GraphValues[Index]);
        }
    }
}

void MMaterialAssetEditor::ShowOn(EMaterialShape InShape, FAssetId Mesh)
{
    Shape = InShape;
    ShapeMesh = Mesh;
    FAssetId Shown = Mesh;
    if (Shape != EMaterialShape::Mesh)
    {
        // One made in code is made when it shows first
        const FString Name = FString::Format("AssetViewer.{}", ShapeNames[static_cast<int32>(Shape)]);
        Shown = FAssetId::FromHash(FName::FromRuntime(Name).GetTypeHash());
        MAssetLoader& Loader = Editor.GetApplication().GetSubsystem<MAssetLoader>();
        if (!Loader.FindMeshData(Shown).IsValid())
        {
            Loader.AddMeshData(Shown, MakeShape(Shape));
        }
    }

    // A graph shows with a material that no file has
    FAssetId Dress = Asset;
    if (bGraphAsset)
    {
        Dress = FAssetId::FromHash(HashCombine(FName("AssetViewer.Graph").GetTypeHash(), Asset.GetTypeHash()));
        FMaterial OfGraph;
        OfGraph.Graph = Asset;
        Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().ShowMaterial(Dress, OfGraph);
    }
    Model.Show(Shown, Dress);
}

FMeshData MMaterialAssetEditor::MakeShape(EMaterialShape Shape)
{
    switch (Shape)
    {
    case EMaterialShape::Cube:
        return LMeshesLibrary::MakeBox(ShapeRadius * 2.0f);
    case EMaterialShape::Plane:
        return LMeshesLibrary::MakePlane(ShapeRadius * 2.0f);
    case EMaterialShape::Cylinder:
        return LMeshesLibrary::MakeCylinder(ShapeRadius, ShapeRadius * 2.0f);
    case EMaterialShape::Sphere:
    case EMaterialShape::Mesh:
        break;
    }
    return LMeshesLibrary::MakeBall(ShapeRadius);
}

void MMaterialAssetEditor::DrawBar()
{
    if (Material.IsSet())
    {
        DrawGraphSwitch();
    }
    LUILibrary::SameLine(16.0f);
    int32 Chosen = Shape == EMaterialShape::Mesh ? IndexNone : static_cast<int32>(Shape);
    static constexpr FStringView ShapeTips[] = {"Sphere\nShows the material on a sphere.", "Cube\nShows the material on a cube.",
        "Plane\nShows the material on a flat plane.", "Cylinder\nShows the material on a cylinder."};
    if (LUILibrary::Segmented("AssetViewer.Shape", ShapeNames, Chosen, ShapeTips))
    {
        ShowOn(static_cast<EMaterialShape>(Chosen));
    }
    LUILibrary::SameLine();
    // A mesh of the project to show the material on, with the one asset picker
    const FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    FPropertyPickerView Mesh = LPropertiesLibrary::DescribeAssetField(ShapeMesh, Context);
    if (!ShapeMesh.IsValid())
    {
        Mesh.Label = FString("Mesh");
    }
    Mesh.Tooltip = FString("Mesh\nPicks a mesh of the project to show the material on.");
    const TFunction<FPropertyPickerView()> GetMeshes = [this, &Context]()
    {
        return LPropertiesLibrary::DescribeAssets(FAssetsAssetTypes::Mesh, ShapeMesh, Context, false);
    };
    const TOptional<FAssetId> Picked = WAssetPickerWidget::Draw(
        "AssetViewer.Mesh", Mesh, GetMeshes, EUIIcon::Box, LUILibrary::GetStyle().Colors.TypeMesh, LUILibrary::Scaled(170.0f),
        Context.Assets, FAssetsAssetTypes::Mesh);
    if (Picked.IsSet())
    {
        ShowOn(EMaterialShape::Mesh, Picked.GetValue());
    }
    LUILibrary::SameLine(16.0f);
    const FStringView Lights[] = {"Studio", "Scene"};
    const FStringView LightTips[] = {"Studio\nLights the preview the same way for every material.", "Scene\nLights the preview with the sun and sky of the open scene."};
    int32 Light = Model.HasSceneLight() ? 1 : 0;
    if (LUILibrary::Segmented("AssetViewer.Light", Lights, Light, LightTips))
    {
        Model.SetSceneLight(Light == 1);
    }
}

void MMaterialAssetEditor::DrawGraphSwitch()
{
    LUILibrary::SameLine(16.0f);
    const bool bGraph = HasGraph();
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Asset);
    const bool bFixed = Entry == nullptr || MAssetRegistry::CheckCanChange(*Entry).IsError();
    const MUIDisabledScope Disabled(!bGraph && (bFixed || !LMaterialsLibrary::GetRules(Material->Kind).bGraphs));
    static constexpr FStringView Names[] = {"Simple", "Graph"};
    const FStringView Tips[] = {"Simple\nShows the values of the material.",
        bGraph ? FStringView("Graph\nShows the nodes that the material is made of.")
               : FStringView("Graph\nMakes the material of nodes. It keeps its look, and you go on from there.")};
    int32 Chosen = Graph.IsValid() ? 1 : 0;
    if (LUILibrary::Segmented("AssetViewer.Graph", Names, Chosen, Tips))
    {
        const TResult<FString> Shown = ShowGraph(Chosen == 1);
        if (Shown.IsError() || !Shown->IsEmpty())
        {
            WMenuListWidget::Notify(Shown);
        }
    }
}

void MMaterialAssetEditor::DrawView(FVector2 Size)
{
    if (!Graph.IsValid())
    {
        Model.Draw(Size);
        return;
    }

    // What the nodes make beside them
    const float Scale = LUILibrary::Scaled(1.0f);
    const float Left = LUILibrary::GetAvailableSize().X - Size.X;
    const float Most = LMathLibrary::Max(Size.X * MostPictureShare, LeastPicture * Scale);
    float Width = LMathLibrary::Round(LMathLibrary::Clamp(PictureWidth * Scale, LeastPicture * Scale, Most));
    Model.Draw(FVector2(Width, Size.Y));
    LUILibrary::SameLine(0.0f);
    (void)LUILibrary::Splitter("AssetViewer.PictureWidth", Width, LeastPicture * Scale, Most, Size.Y);
    PictureWidth = Width / Scale;
    LUILibrary::SameLine(0.0f);
    Graph->DrawView(FVector2(LUILibrary::GetAvailableSize().X - Left, Size.Y));
}

void MMaterialAssetEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    if (Graph.IsValid())
    {
        Graph->DrawFields(Fields);
    }
    else if (Material.IsSet())
    {
        DrawValues(Fields);
    }
}

void MMaterialAssetEditor::DrawValues(WAssetFieldsWidget& Fields)
{
    FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    Context.Base = &Base;
    Context.bChangedOnly = bChangedOnly;
    (void)LUILibrary::Checkbox("Changed only", bChangedOnly);
    LUILibrary::Tooltip("Shows only the values this material changes from the one it is based on");
    bool bNew = false;
    if (HasGraph())
    {
        // The graph has taken the place of these
        for (const FStringView Hidden : {"Color", "Metallic", "Roughness", "Kind", "Opacity", "bCutOut", "ColorMap", "NormalMap", "NormalStrength", "OrmMap", "Tiling", "Emissive",
                 "EmissiveStrength", "LineColor", "Square"})
        {
            Context.HiddenProperties.Add(Hidden);
        }
        bNew = DrawGraphValues(Fields, Context, LUILibrary::GetAvailableSize().X);
    }
    Context.HiddenProperties.Add("Values");
    bNew |= Fields.Draw("Values", LReflectionLibrary::GetStruct<FMaterial>(), &Material.GetValue(), MoveTemp(Context));
    if (bNew)
    {
        // Everything that has the material shows the change at once
        bChanged = true;
        Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().ShowMaterial(Asset, *Material);
    }
}

bool MMaterialAssetEditor::DrawGraphValues(WAssetFieldsWidget& Fields, const FPropertyGridContext& Context, float Width)
{
    static constexpr FStringView Section = "Graph Values";
    {
        const WUICanvasWidget Header("Facts.GraphValuesHeader", FVector2(Width, LUILibrary::Scaled(LUILibrary::GetStyle().Metrics.RowHeight)));
        Fields.DrawHeader(Header, Section, 0.0f);
    }
    if (WAssetFieldsWidget::IsFolded(Fields.GetData(), Section))
    {
        return false;
    }

    // One row for each, called what the graph calls it
    TArray<FPropertyRowView> Rows;
    for (int32 Index = 0; Index < GraphValues.Num(); ++Index)
    {
        FMaterialValue& Value = GraphValues[Index];
        FPropertyGridContext Own = Context;
        Own.HiddenProperties.Clear();
        Own.Base = &GraphDefaults[Index];
        const FStringView Kinds[] = {"Number", "Color", "Image"};
        TOptional<FPropertyRowView> Row = LPropertiesLibrary::BuildRow(
            FString::Format("GraphValues.{}", Value.Name), LReflectionLibrary::GetStruct<FMaterialValue>(), &Value, Kinds[static_cast<int32>(Value.Kind)], Own);
        if (Row.IsSet() && LTextSearchLibrary::Matches(Fields.GetData().Search, {Value.Name}))
        {
            Row->Label = Value.Name;
            Row->Tooltip = "A value of the graph, by the name that it has there";
            Rows.Add(MoveTemp(*Row));
        }
    }
    const MUIDisabledScope Disabled(Fields.GetData().bReadOnly);
    if (Rows.IsEmpty() || !WPropertyGridWidget::DrawRows("Facts.GraphValues", Rows, Context))
    {
        return false;
    }
    KeepGraphValues();
    return true;
}

void MMaterialAssetEditor::Render(MRenderer& Renderer)
{
    if (Graph.IsValid())
    {
        Graph->Render(Renderer);
    }
    Model.Render(Renderer);
}
