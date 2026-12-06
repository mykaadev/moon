#include "Rendering/MWorldRenderer.h"

#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Meshes/Data/FMeshData.h"
#include "Meshes/Library/FMeshes.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/FCameraView.h"
#include "Rendering/Library/FRenderFrames.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/Library/FSpriteBatches.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "UI/UITypes.h"
#include "UI/Widgets/SUIPainter.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogWorldRenderer{"World"};

MWorldRenderer::MWorldRenderer(MRenderAssets& InAssets, MRenderer& InRenderer)
    : Assets(InAssets),
      Renderer(InRenderer),
      InstanceScene(InRenderer.CreateInstanceScene())
{
}

MWorldRenderer::~MWorldRenderer()
{
    Renderer.ReleaseInstanceScene(InstanceScene);
}

void MWorldRenderer::SetEditRules(TFunction<bool(MEntity)> IsHidden, bool bDimInactive)
{
    Tracker.SetEditRules(MoveTemp(IsHidden), bDimInactive);
}

void MWorldRenderer::ApplyCamera(const FRenderFrame& Frame)
{
    if (!Frame.Camera.bValid)
    {
        return;
    }
    Renderer.SetCamera(FRenderFrames::GetPlaneView(Frame, Renderer.GetOutputSize()));
}

void MWorldRenderer::DrawMeshes(MWorld& World, const FRenderFrame& Frame, MWorld* Overlay)
{
    WarnOnRise(Frame.bSeveralSuns, bSeveralSuns,
        "The scene has several directional lights; only the brightest lights it. Turn the others off or remove them.");
    WarnOnRise(Frame.bSeveralSkies, bSeveralSkies,
        "The scene has several sky lights; only the brightest lights it. Turn the others off or remove them.");
    if (!Frame.bScene)
    {
        return;
    }
    UpdateInstances(World, Frame.Alpha, Overlay);
    Renderer.StartScene(Frame.Scene, InstanceScene);
    DrawLights(Frame);
    if (Frame.bPartBoxes)
    {
        DrawPartBoxes(World);
    }
}

void MWorldRenderer::UpdateInstances(MWorld& World, float Alpha, MWorld* Overlay)
{
    // A mesh read again from its changed file is a new mesh, which every entity showing it takes. A
    // moved origin moves every place the renderer keeps, and no change list hears of it
    if (Assets.GetMeshReloads() != MeshReloads || World.GetOrigin() != Origin)
    {
        MeshReloads = Assets.GetMeshReloads();
        Origin = World.GetOrigin();
        Tracker.Reset();
    }
    TArray<FRenderMesh> Sets;
    TArray<int32> Removed;
    if (Tracker.Gather(World, Alpha, Sets, Removed, Overlay))
    {
        Renderer.ResetInstances(InstanceScene);
        Pending.Clear();
        Lit.Clear();
    }
    for (const int32 Slot : Removed)
    {
        Renderer.RemoveInstance(InstanceScene, Slot);
        Pending.Remove(Slot);
        Lit.Remove(Slot);
    }
    for (const FRenderMesh& Mesh : Sets)
    {
        SendMesh(Mesh);
    }

    // Each mesh loads on a worker the first time it is seen, and draws once it is loaded
    TArray<int32> Loaded;
    for (const auto& [Slot, Mesh] : Pending)
    {
        if (Assets.FindMesh(Mesh.Mesh).IsValid())
        {
            Loaded.Add(Slot);
        }
    }
    for (const int32 Slot : Loaded)
    {
        const FRenderMesh Mesh = Pending.FindChecked(Slot);
        SendMesh(Mesh);
    }
    ENGINE_TRACE_COUNTER("Render.InstancesUploaded", Sets.Num() + Loaded.Num());
}

void MWorldRenderer::DrawLights(const FRenderFrame& Frame)
{
    TArray<FRenderLight> Lights = Frame.Lights;
    for (const auto& [Slot, Mesh] : Lit)
    {
        if (const TSharedPtr<MStaticMesh> Found = Assets.FindMesh(Mesh.Mesh))
        {
            FRenderFrames::AddMeshLights(Found->GetLights(), Mesh, Lights);
        }
    }
    for (const FRenderLight& Light : Lights)
    {
        if (Frame.bLocalLights)
        {
            Renderer.DrawLight(Light);
        }
        if (Frame.bLightRanges)
        {
            FRenderViews::DrawLightRange(Renderer, Light);
        }
    }
}

void MWorldRenderer::DrawPartBoxes(MWorld& World)
{
    // A part an entity draws, in a color of its own between green and violet, so it never looks
    // like a warning; a name its mesh lacks, in red around the whole mesh; a part that no entity
    // under its body draws, in orange where it rests on that body
    World.Each<FStaticMeshComponent, FTransformComponent>(
        [this](MEntity Entity, const FStaticMeshComponent& Mesh, const FTransformComponent& Transform)
        {
            const TSharedPtr<const FMeshData> Data =
                Mesh.bVisible && Entity.IsActive() ? Assets.GetLoader().FindMeshData(Mesh.Mesh) : nullptr;
            if (!Data.IsValid() || Data->Parts.IsEmpty())
            {
                return;
            }
            if (!Mesh.Part.IsEmpty())
            {
                const int32 Part = FMeshes::FindPart(*Data, Mesh.Part);
                const FMeshPart* const Piece = Data->Parts.IsValidIndex(Part) ? &Data->Parts[Part] : nullptr;
                const uint64 Key = FMeshes::GetPartKey(Mesh.Part);
                DrawBox(Transform.World, Piece != nullptr ? Piece->BoundsMin : Data->BoundsMin,
                    Piece != nullptr ? Piece->BoundsMax : Data->BoundsMax,
                    Piece != nullptr ? FColor::FromHsv(static_cast<float>(100 + Key % 180), 0.6f, 1.0f)
                                     : FRenderViews::MissingPartColor);
                return;
            }

            const TSet<uint64> Drawn = GetDrawnParts(Entity, Mesh.Mesh);
            for (const FMeshPart& Piece : Data->Parts)
            {
                if (Data->Nodes.IsValidIndex(Piece.Node)
                    && !Drawn.Contains(FMeshes::GetPartKey(Data->Nodes[Piece.Node].Name)))
                {
                    const FTransform Rest = FMeshes::GetNodeTransform(*Data, Piece.Node) * Transform.World;
                    DrawBox(Rest, Piece.BoundsMin, Piece.BoundsMax, FRenderViews::UndrawnPartColor);
                }
            }
        });
}

TSet<uint64> MWorldRenderer::GetDrawnParts(MEntity Body, FAssetId Mesh)
{
    TSet<uint64> Drawn;
    TArray<MEntity> Under = Body.GetChildren();
    while (!Under.IsEmpty())
    {
        const MEntity Child = Under.Pop();
        const FStaticMeshComponent* const ChildMesh = Child.Find<FStaticMeshComponent>();
        if (ChildMesh != nullptr && ChildMesh->Mesh == Mesh && !ChildMesh->Part.IsEmpty())
        {
            Drawn.Add(FMeshes::GetPartKey(ChildMesh->Part));
        }
        Under.Append(Child.GetChildren());
    }
    return Drawn;
}

void MWorldRenderer::DrawBox(const FTransform& World, const FVector& Min, const FVector& Max, FColor Color)
{
    // Corner N takes X from Max when bit 0 is set, Y when bit 1 is, Z when bit 2 is; each edge joins two corners one
    // bit apart
    FVector Corners[8];
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        Corners[Corner] = World.TransformPosition(
            {(Corner & 1) != 0 ? Max.X : Min.X, (Corner & 2) != 0 ? Max.Y : Min.Y, (Corner & 4) != 0 ? Max.Z : Min.Z});
    }
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        for (const int32 Bit : {1, 2, 4})
        {
            if ((Corner & Bit) == 0)
            {
                Renderer.DrawLine3D(Corners[Corner], Corners[Corner | Bit], Color, 1.5f, EDepthTest::OnTop);
            }
        }
    }
}

void MWorldRenderer::SendMesh(const FRenderMesh& Mesh)
{
    const TSharedPtr<MStaticMesh> Found = Assets.FindMesh(Mesh.Mesh);
    if (!Found.IsValid())
    {
        Assets.RequestMesh(Mesh.Mesh);
        Renderer.RemoveInstance(InstanceScene, Mesh.Slot);
        Pending.Add(Mesh.Slot, Mesh);
        Lit.Remove(Mesh.Slot);
        return;
    }
    if (Mesh.PartKey != 0 && Found->FindPart(Mesh.PartKey) == IndexNone
        && !MissingParts.Contains(HashCombine(Mesh.Mesh.GetTypeHash(), Mesh.PartKey)))
    {
        MissingParts.Add(HashCombine(Mesh.Mesh.GetTypeHash(), Mesh.PartKey));
        const FAssetEntry* const Asset = Assets.GetRegistry().Find(Mesh.Mesh);
        FLog::Warning(LogWorldRenderer, "An entity names a part that the mesh '{}' does not have, so it draws nothing.",
            Asset != nullptr ? Asset->SourcePath : Mesh.Mesh.ToString());
    }
    Renderer.SetInstance(InstanceScene, Found, Mesh);
    Pending.Remove(Mesh.Slot);

    // A mesh's lamps shine from its body
    if (Found->GetLights().IsEmpty() || Mesh.PartKey != 0)
    {
        Lit.Remove(Mesh.Slot);
    }
    else
    {
        Lit.Add(Mesh.Slot, Mesh);
    }
}

void MWorldRenderer::WarnOnRise(bool bNow, bool& bBefore, const char* Message)
{
    if (bNow && !bBefore)
    {
        FLog::Warning(LogWorldRenderer, "{}", Message);
    }
    bBefore = bNow;
}

void MWorldRenderer::DrawSprites(const FRenderFrame& Frame)
{
    // Each run of sprites that share a texture is one call: their triangles, with their tints and regions in the
    // corners
    const TArray<FSpriteBatch> Batches = FSpriteBatches::MakeBatches(Frame.Sprites);
    const FCameraView Camera = Renderer.GetCamera();
    const FVector2 OutputSize = Renderer.GetOutputSize();
    TArray<FRenderVertex> Vertices;
    TArray<int32> Indices;
    for (const FSpriteBatch& Batch : Batches)
    {
        const MTexture* const Texture = FindTexture(Batch.Texture);
        if (Texture == nullptr)
        {
            continue;
        }
        Vertices.SetNum(0);
        Indices.SetNum(0);
        for (int32 Index = Batch.First; Index < Batch.First + Batch.Count; ++Index)
        {
            FSpriteBatches::AddQuad(Vertices, Indices, Frame.Sprites[Index], Camera, OutputSize, Texture->GetSize());
        }
        Renderer.DrawTriangles(Texture, Vertices, Indices);
    }
    ENGINE_TRACE_COUNTER("Render.Sprites", Frame.Sprites.Num());
    ENGINE_TRACE_COUNTER("Render.SpriteBatches", Batches.Num());
}

const MTexture* MWorldRenderer::FindTexture(FAssetId Id)
{
    // A texture that is not loaded yet is requested, and drawn once a worker has decoded it
    if (const TSharedPtr<MTexture> Texture = Assets.FindTexture(Id))
    {
        return Texture.Get();
    }
    Assets.RequestTexture(Id);
    return nullptr;
}

void MWorldRenderer::DrawDebug(const FRenderFrame& Frame)
{
    for (const FDebugShape& Shape : Frame.DebugShapes)
    {
        DrawShape(Renderer, Frame.Plane, Shape);
    }
}

void MWorldRenderer::DrawShape(MRenderer& Renderer, const FScenePlane& Plane, const FDebugShape& Shape)
{
    switch (Shape.Kind)
    {
    case EDebugShape::Line:
    case EDebugShape::Circle:
    case EDebugShape::Box:
    {
        // In a 3D scene they are 3D lines on the plane, over the scene
        if (Renderer.HasScene())
        {
            const TArray<FVector> Points = GetPlaneSegments(Plane, Shape);
            for (int32 Index = 0; Index + 1 < Points.Num(); Index += 2)
            {
                Renderer.DrawLine3D(Points[Index], Points[Index + 1], Shape.Color, 1.0f, EDepthTest::OnTop);
            }
            break;
        }

        // Without one, a line or a circle of the 2D drawing, and a box as four of its lines
        if (Shape.Kind == EDebugShape::Line)
        {
            Renderer.DrawWorldLine(Plane.ToPlane(Shape.From), Plane.ToPlane(Shape.To), Shape.Color);
        }
        else if (Shape.Kind == EDebugShape::Circle)
        {
            Renderer.DrawWorldCircle(Plane.ToPlane(Shape.From), Shape.Radius, Shape.Color);
        }
        else
        {
            const TArray<FVector> Points = GetPlaneSegments(Plane, Shape);
            for (int32 Index = 0; Index + 1 < Points.Num(); Index += 2)
            {
                Renderer.DrawWorldLine(Plane.ToPlane(Points[Index]), Plane.ToPlane(Points[Index + 1]), Shape.Color);
            }
        }
        break;
    }
    case EDebugShape::Line3D:
        Renderer.DrawLine3D(
            Shape.From, Shape.To, Shape.Color, Shape.Thickness, Shape.bOnTop ? EDepthTest::OnTop : EDepthTest::Tested);
        break;
    case EDebugShape::Point3D:
        Renderer.DrawPoint3D(
            Shape.From, Shape.Color, Shape.Thickness, Shape.bOnTop ? EDepthTest::OnTop : EDepthTest::Tested);
        break;
    case EDebugShape::Text: break;
    }
}

TArray<FVector> MWorldRenderer::GetPlaneSegments(const FScenePlane& Plane, const FDebugShape& Shape)
{
    static constexpr int32 CircleSegments = 32;
    const FVector2 Center = Plane.ToPlane(Shape.From);
    const float Depth = Plane.GetDepth(Shape.From);
    TArray<FVector2> Corners;
    switch (Shape.Kind)
    {
    case EDebugShape::Line: Corners = {Center, Plane.ToPlane(Shape.To)}; break;
    case EDebugShape::Circle:
        for (int32 Index = 0; Index < CircleSegments; ++Index)
        {
            const float Angle = 2.0f * FMath::Pi * static_cast<float>(Index) / static_cast<float>(CircleSegments);
            const float NextAngle =
                2.0f * FMath::Pi * static_cast<float>(Index + 1) / static_cast<float>(CircleSegments);
            Corners.Add(Center + FVector2::FromAngle(Angle) * Shape.Radius);
            Corners.Add(Center + FVector2::FromAngle(NextAngle) * Shape.Radius);
        }
        break;
    case EDebugShape::Box:
    {
        // The corners, turned with the box's facing: X along it, Y across
        const FVector2 Along = FVector2::FromAngle(Plane.ToPlaneAngle(Shape.Rotation)) * (Shape.Size.X * 0.5f);
        const FVector2 Across = FVector2{-Along.Y, Along.X}.GetSafeNormal() * (Shape.Size.Y * 0.5f);
        const FVector2 Box[] = {
            Center + Along + Across, Center - Along + Across, Center - Along - Across, Center + Along - Across};
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Corners.Add(Box[Index]);
            Corners.Add(Box[(Index + 1) % 4]);
        }
        break;
    }
    case EDebugShape::Line3D:
    case EDebugShape::Point3D:
    case EDebugShape::Text:    break;
    }
    TArray<FVector> Points;
    Points.Reserve(Corners.Num());
    for (const FVector2 Corner : Corners)
    {
        Points.Add(Plane.FromPlane(Corner, Depth));
    }
    return Points;
}

void MWorldRenderer::DrawDebugTexts(
    TArrayView<const FDebugShape> Shapes, const TOptional<FCameraView>& View, const SUIPainter& Painter, FUIFont Font)
{
    if (!View.IsSet())
    {
        return;
    }

    // The same size at any zoom, with a dark copy behind for any background
    static constexpr float FontSize = 13.0f;
    for (const FDebugShape& Shape : Shapes)
    {
        if (Shape.Kind != EDebugShape::Text)
        {
            continue;
        }
        const FCameraPoint Point = View->Project(Shape.From, Painter.GetSize());
        if (Point.Depth <= 0.0f)
        {
            continue;
        }
        const FVector2 Position = Point.Screen - SUIPainter::MeasureText(Font, FontSize, Shape.Text) * 0.5f;
        Painter.Text(Font, FontSize, Position + FVector2{1.0f, 1.0f}, Shape.Text, FColor::Black().WithAlpha(180));
        Painter.Text(Font, FontSize, Position, Shape.Text, Shape.Color);
    }
}
