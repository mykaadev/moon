#include "Editor/MaterialEditor/Objects/MMaterialPreviewPane.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Materials/Types/FMaterial.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Authoring/Graphs/Objects/MGraph.h"
#include "Core/Profiling/Objects/MTraceScope.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "Rendering/Assets/AMaterialAsset.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/MaterialGraphs/Objects/MMaterialWriter.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "Rendering/MaterialGraphs/Types/FMaterialPreviews.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "World/Graphs/Types/GraphKindTypes.h"

MMaterialPreviewPane::MMaterialPreviewPane(IEditorContext& InEditor, FAssetId Asset)
    : Editor(InEditor)
    , Shader(FAssetId::FromHash(HashCombine(FName("MaterialPreview.Graph").GetTypeHash(), Asset.GetTypeHash())))
    , Material(FAssetId::FromHash(HashCombine(FName("MaterialPreview.Material").GetTypeHash(), Asset.GetTypeHash())))
{
}

MMaterialPreviewPane::~MMaterialPreviewPane()
{
    if (Scene != IndexNone)
    {
        Editor.GetApplication().GetSubsystem<MRenderer>().ReleaseInstanceScene(Scene);
    }
}

void MMaterialPreviewPane::Read(const MGraph& Graph)
{
    FMaterialPreviews Previews = MMaterialWriter::WritePreviews(*static_cast<const FMaterialGraph*>(Graph.GetObject()));
    Nodes = MoveTemp(Previews.Nodes);
    bMoves = Previews.bMoves;
    if (Nodes.IsEmpty())
    {
        return;
    }
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    Assets.ShowGraphCode(Shader, MoveTemp(Previews.Code));
    FMaterial Look;
    Look.Graph = Shader;
    Assets.ShowMaterial(Material, Look);
}

void MMaterialPreviewPane::Update(FGraphPicture& Picture, FStringView)
{
    // The compiler answers a moment after the graph changed
    const FString Error = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().GetGraphError(Shader);
    if (const TOptional<FGraphProblem> Mistake = MMaterialWriter::ReadMistake(Error); Mistake.IsSet())
    {
        FGraphNodeView* const Node = Picture.Nodes.FindByPredicate([&Mistake](const FGraphNodeView& Each) { return Each.Id == Mistake->Part; });
        if (Node != nullptr && Node->Problem.IsEmpty())
        {
            Node->bBroken = true;
            Node->Problem = Mistake->Message;
        }
    }
    if (!Texture.IsValid())
    {
        return;
    }
    const int32 Rows = (ShownNodes.Num() + FMaterialPreviews::Columns - 1) / FMaterialPreviews::Columns;
    const FVector2 Share = FVector2(1.0f / static_cast<float>(FMaterialPreviews::Columns), 1.0f / static_cast<float>(Rows));
    for (int32 Index = 0; Index < ShownNodes.Num(); ++Index)
    {
        FGraphNodeView* const Node = Picture.Nodes.FindByPredicate([&Id = ShownNodes[Index]](const FGraphNodeView& Each) { return Each.Id == Id; });
        if (Node == nullptr || !Node->PicturePlace.IsSet())
        {
            continue;
        }
        const FVector2 Cell = FVector2(static_cast<float>(Index % FMaterialPreviews::Columns), static_cast<float>(Index / FMaterialPreviews::Columns));
        Node->PictureTexture = Texture->GetUITextureId();
        Node->PictureMin = Cell * Share;
        Node->PictureMax = Node->PictureMin + Share;
    }
}

void MMaterialPreviewPane::Render(MRenderer& Renderer)
{
    // The material gets its new look once the shader of the changed graph is there, and until then the picture stays as it is
    if (Nodes.IsEmpty())
    {
        return;
    }
    const TSharedPtr<const AMaterialAsset> Now = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().FindMaterial(Material);
    if (!Now.IsValid() || !Now->HasGraph() || (Now == Drawn && !bMoves))
    {
        return;
    }
    if (Now != Drawn)
    {
        ShownNodes = Nodes;
        Drawn = Now;
    }
    DrawPicture(Renderer);
}

void MMaterialPreviewPane::DrawPicture(MRenderer& Renderer)
{
    ENGINE_TRACE_SCOPE("MaterialGraphs.Previews");
    const FVector2 Cells = FVector2(static_cast<float>(FMaterialPreviews::Columns), static_cast<float>((ShownNodes.Num() + FMaterialPreviews::Columns - 1) / FMaterialPreviews::Columns));
    if (!Square.IsValid())
    {
        TResult<TUniquePtr<AStaticMeshAsset>> Made = Renderer.CreateMesh(LMeshesLibrary::MakePlane(1.0f), {}, [](FAssetId, EMaterialImage) { return TSharedPtr<ATextureAsset>(); }, "Previews of nodes");
        if (Made.IsError())
        {
            return;
        }
        Square = TSharedPtr<AStaticMeshAsset>(Made.StealValue());
        Scene = Renderer.CreateInstanceScene();
    }
    if (!Renderer.FitRenderTarget(Texture, Cells * CellSize))
    {
        return;
    }

    // Seen from above, with the right of the picture along Y and its top along X
    FRenderMesh Instance;
    Instance.Transform.Scale = FVector(Cells.Y, Cells.X, 1.0f);
    Instance.Slot = 0;
    Instance.bCastShadows = false;
    Renderer.SetInstance(Scene, Square, Drawn, Instance);
    FSceneView View;
    View.Eye = FVector(0.0f, 0.0f, 100.0f);
    View.Rotation = FQuat::FromAxisAngle(FVector::Right(), LMathLibrary::Pi * 0.5f);
    View.Projection = ECameraProjection::Orthographic;
    View.ViewSize = LMathLibrary::Min(Cells.X, Cells.Y);
    const float Seconds = static_cast<float>(Editor.GetApplication().GetRunSeconds());
    View.Time = Seconds - LMathLibrary::Floor(Seconds / FSceneView::TimeAround) * FSceneView::TimeAround;
    View.Look = MRenderViewRegistry::Unlit.Look;
    Renderer.SetRenderTarget(Texture.Get());
    Renderer.Clear(FColor::Black());
    Renderer.StartScene(View, Scene);
    Renderer.SetRenderTarget(nullptr);
}
