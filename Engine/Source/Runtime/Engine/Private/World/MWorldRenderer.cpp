#include "World/MWorldRenderer.h"

#include "Assets/MAssetManager.h"
#include "Debug/MDebugDraw.h"
#include "Rendering/FCameraView.h"
#include "Rendering/Library/FLightDebug.h"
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
    if (Frame.bSeveralSuns && !bSeveralSuns)
    {
        FLog::Warning(LogWorldRenderer, "The scene has several directional lights; only the brightest lights it. Turn the others off or remove them.");
    }
    bSeveralSuns = Frame.bSeveralSuns;
    if (Frame.bSeveralSkies && !bSeveralSkies)
    {
        FLog::Warning(LogWorldRenderer, "The scene has several sky lights; only the brightest lights it. Turn the others off or remove them.");
    }
    bSeveralSkies = Frame.bSeveralSkies;
    if (!Frame.bScene)
    {
        return;
    }
    Renderer.StartScene(Frame.Scene);
    TArray<FRenderLight> MeshLights;
    for (const FRenderMesh& Entry : Frame.Meshes)
    {
        // Each mesh loads on a worker the first time it is seen, and draws once it is loaded
        const TSharedPtr<MStaticMesh> Mesh = Assets.FindMesh(Entry.Mesh);
        if (!Mesh.IsValid())
        {
            Assets.RequestMesh(Entry.Mesh);
            continue;
        }
        Renderer.DrawMesh(*Mesh, Entry.Transform, Entry.Tint, Entry.bCastShadows, Entry.EmissiveScale, Entry.Cell);
        FRenderFrames::AddMeshLights(Mesh->GetLights(), Entry, MeshLights);
    }
    for (const FRenderLight& Light : Frame.Lights)
    {
        Renderer.DrawLight(Light);
    }
    for (const FRenderLight& Light : MeshLights)
    {
        Renderer.DrawLight(Light);
    }
    if (Frame.bLightRanges)
    {
        for (const FRenderLight& Light : Frame.Lights)
        {
            FLightDebug::DrawRange(Renderer, Light);
        }
        for (const FRenderLight& Light : MeshLights)
        {
            FLightDebug::DrawRange(Renderer, Light);
        }
    }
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
    const FVector2 Center = Plane.ToPlane(Shape.From);
    switch (Shape.Kind)
    {
        case EDebugShape::Line:
            Renderer.DrawWorldLine(Center, Plane.ToPlane(Shape.To), Shape.Color);
            break;
        case EDebugShape::Circle:
            Renderer.DrawWorldCircle(Center, Shape.Radius, Shape.Color);
            break;
        case EDebugShape::Box:
        {
            // The corners, turned with the box's facing: X along it, Y across
            const FVector2 Along = FVector2::FromAngle(Plane.ToPlaneAngle(Shape.Rotation)) * (Shape.Size.X * 0.5f);
            const FVector2 Across = FVector2{-Along.Y, Along.X}.GetSafeNormal() * (Shape.Size.Y * 0.5f);
            const FVector2 Corners[] = {Center + Along + Across, Center - Along + Across, Center - Along - Across, Center + Along - Across};
            for (int32 Index = 0; Index < 4; ++Index)
            {
                Renderer.DrawWorldLine(Corners[Index], Corners[(Index + 1) % 4], Shape.Color);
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
