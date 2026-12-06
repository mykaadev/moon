#include "World/MWorldRenderer.h"

#include "Assets/MAssetManager.h"
#include "Debug/MDebugDraw.h"
#include "Rendering/FCameraView.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "World/Data/FRenderFrame.h"
#include "UI/UITypes.h"
#include "UI/Widgets/SUIPainter.h"
#include "World/Library/FRenderFrames.h"
#include "World/Library/FSpriteBatches.h"

static constexpr FLogCategory LogWorldRenderer{"World"};

MWorldRenderer::MWorldRenderer(MAssetManager& InAssets)
    : Assets(InAssets)
{
}

MWorldRenderer::~MWorldRenderer() = default;

void MWorldRenderer::ApplyCamera(const FRenderFrame& Frame, MRenderer& Renderer)
{
    if (!Frame.Camera.bValid)
    {
        return;
    }
    Renderer.SetCamera(FRenderFrames::GetPlaneView(Frame, Renderer.GetOutputSize()));
}

void MWorldRenderer::DrawMeshes(const FRenderFrame& Frame, MRenderer& Renderer)
{
    WarnOnRise(Frame.bSeveralSuns, bSeveralSuns, "The scene has several directional lights; only the brightest lights it. Turn the others off or remove them.");
    WarnOnRise(Frame.bSeveralSkies, bSeveralSkies, "The scene has several sky lights; only the brightest lights it. Turn the others off or remove them.");
    if (!Frame.bScene)
    {
        return;
    }
    Renderer.StartScene(Frame.Scene);
    TArray<FRenderLight> Lights = Frame.Lights;
    for (const FRenderMesh& Entry : Frame.Meshes)
    {
        // Each mesh loads on a worker the first time it is seen, and draws once it is loaded
        const TSharedPtr<MStaticMesh> Mesh = Assets.FindMesh(Entry.Mesh);
        if (!Mesh.IsValid())
        {
            Assets.RequestMesh(Entry.Mesh);
            continue;
        }
        Renderer.DrawMesh(*Mesh, Entry.Transform, Entry.Tint, Entry.bCastShadows, Entry.EmissiveScale, Entry.Cell, Entry.bMoved, Entry.Id);
        FRenderFrames::AddMeshLights(Mesh->GetLights(), Entry, Lights);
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

void MWorldRenderer::WarnOnRise(bool bNow, bool& bBefore, const char* Message)
{
    if (bNow && !bBefore)
    {
        FLog::Warning(LogWorldRenderer, "{}", Message);
    }
    bBefore = bNow;
}

void MWorldRenderer::DrawSprites(const FRenderFrame& Frame, MRenderer& Renderer)
{
    // Each run of sprites that share a texture is one call: their triangles, with their tints and regions in the corners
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

void MWorldRenderer::DrawDebug(const FRenderFrame& Frame, MRenderer& Renderer)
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
            Renderer.DrawLine3D(Shape.From, Shape.To, Shape.Color, Shape.Thickness, Shape.bOnTop ? EDepthTest::OnTop : EDepthTest::Tested);
            break;
        case EDebugShape::Point3D:
            Renderer.DrawPoint3D(Shape.From, Shape.Color, Shape.Thickness, Shape.bOnTop ? EDepthTest::OnTop : EDepthTest::Tested);
            break;
        case EDebugShape::Text:
            break;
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
        case EDebugShape::Line:
            Corners = {Center, Plane.ToPlane(Shape.To)};
            break;
        case EDebugShape::Circle:
            for (int32 Index = 0; Index < CircleSegments; ++Index)
            {
                const float Angle = 2.0f * FMath::Pi * static_cast<float>(Index) / static_cast<float>(CircleSegments);
                const float NextAngle = 2.0f * FMath::Pi * static_cast<float>(Index + 1) / static_cast<float>(CircleSegments);
                Corners.Add(Center + FVector2::FromAngle(Angle) * Shape.Radius);
                Corners.Add(Center + FVector2::FromAngle(NextAngle) * Shape.Radius);
            }
            break;
        case EDebugShape::Box:
        {
            // The corners, turned with the box's facing: X along it, Y across
            const FVector2 Along = FVector2::FromAngle(Plane.ToPlaneAngle(Shape.Rotation)) * (Shape.Size.X * 0.5f);
            const FVector2 Across = FVector2{-Along.Y, Along.X}.GetSafeNormal() * (Shape.Size.Y * 0.5f);
            const FVector2 Box[] = {Center + Along + Across, Center - Along + Across, Center - Along - Across, Center + Along - Across};
            for (int32 Index = 0; Index < 4; ++Index)
            {
                Corners.Add(Box[Index]);
                Corners.Add(Box[(Index + 1) % 4]);
            }
            break;
        }
        case EDebugShape::Line3D:
        case EDebugShape::Point3D:
        case EDebugShape::Text:
            break;
    }
    TArray<FVector> Points;
    Points.Reserve(Corners.Num());
    for (const FVector2 Corner : Corners)
    {
        Points.Add(Plane.FromPlane(Corner, Depth));
    }
    return Points;
}

void MWorldRenderer::DrawDebugTexts(TArrayView<const FDebugShape> Shapes, const TOptional<FCameraView>& View, const SUIPainter& Painter, FUIFont Font)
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
