#include "World/MWorldRenderer.h"

#include "Assets/MAssetManager.h"
#include "Assets/MAssetRegistry.h"
#include "Debug/MDebugDraw.h"
#include "Rendering/FCameraView.h"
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
    if (!Frame.bScene)
    {
        return;
    }
    Renderer.StartScene(Frame.Scene);
    int32 PartCount = 0;
    for (const FRenderMesh& Entry : Frame.Meshes)
    {
        // Each mesh loads on a worker the first time it is seen, and draws once it is loaded
        const TSharedPtr<MStaticMesh> Mesh = Assets.FindMesh(Entry.Mesh);
        if (!Mesh.IsValid())
        {
            Assets.RequestMesh(Entry.Mesh);
            continue;
        }

        // A part name the mesh lacks draws nothing, and is warned about once
        const int32 Part = Entry.PartKey != 0 ? Mesh->FindPart(Entry.PartKey) : -1;
        if (Entry.PartKey != 0 && Part < 0)
        {
            const uint64 Missing = HashCombine(Entry.Mesh.GetTypeHash(), Entry.PartKey);
            if (!MissingParts.Contains(Missing))
            {
                MissingParts.Add(Missing);
                const FAssetEntry* const Asset = Assets.GetRegistry().Find(Entry.Mesh);
                FLog::Warning(LogWorldRenderer, "An entity names a part that the mesh '{}' does not have, so it draws nothing.", Asset != nullptr ? Asset->SourcePath : Entry.Mesh.ToString());
            }
            continue;
        }
        PartCount += Part >= 0 ? 1 : 0;
        Renderer.DrawMesh(*Mesh, Entry.Transform, Entry.Tint, Entry.bCastShadows, Entry.EmissiveScale, Part);
    }
    ENGINE_TRACE_COUNTER("Render.MeshParts", PartCount);
    if (Frame.bShowParts)
    {
        DrawPartBoxes(Frame, Renderer);
    }
}

void MWorldRenderer::AddCategories(MDebugDraw& Debug)
{
    Debug.AddCategory({.Name = FString(PartsCategory), .Label = "Mesh Parts", .Group = "Meshes", .Color = FColor::FromHex(0x86A9F4)});
    Debug.AddCategory({.Name = FString(TexturesCategory), .Label = "Resident Textures", .Group = "Textures", .Color = FColor::FromHex(0xC2A6F4)});
}

void MWorldRenderer::DrawPartBoxes(const FRenderFrame& Frame, MRenderer& Renderer)
{
    // A part an entity draws, in a color of its own between green and violet, so it never looks
    // like a warning; a name the mesh lacks, in red around the whole mesh
    static constexpr FColor Missing{230, 72, 72, 255};
    static constexpr FColor Undrawn{240, 160, 60, 255};
    TArray<uint64> Drawn;
    for (const FRenderMesh& Entry : Frame.Meshes)
    {
        const TSharedPtr<MStaticMesh> Mesh = Assets.FindMesh(Entry.Mesh);
        if (!Mesh.IsValid() || Entry.PartKey == 0)
        {
            continue;
        }
        const int32 Part = Mesh->FindPart(Entry.PartKey);
        const FMatrix44 Placed = FMatrix44::FromTransform(Entry.Transform);
        if (Part < 0)
        {
            DrawBox(Renderer, Placed, Mesh->GetBoundsMin(), Mesh->GetBoundsMax(), Missing);
            continue;
        }
        const TArrayView<const MStaticMesh::FPart> Parts = Mesh->GetParts();
        const MStaticMesh::FPart& Piece = Parts[Part];
        DrawBox(Renderer, Placed * Piece.RestInverse, Piece.BoundsMin, Piece.BoundsMax, FColor::FromHsv(static_cast<float>(100 + Entry.PartKey % 180), 0.6f, 1.0f));
        Drawn.AddUnique(HashCombine(Entry.Mesh.GetTypeHash(), Entry.PartKey));
    }

    // A part that no entity draws shows where it rests on each body of its mesh
    for (const FRenderMesh& Entry : Frame.Meshes)
    {
        const TSharedPtr<MStaticMesh> Mesh = Assets.FindMesh(Entry.Mesh);
        if (!Mesh.IsValid() || Entry.PartKey != 0)
        {
            continue;
        }
        const FMatrix44 Placed = FMatrix44::FromTransform(Entry.Transform);
        for (const MStaticMesh::FPart& Piece : Mesh->GetParts())
        {
            if (!Drawn.Contains(HashCombine(Entry.Mesh.GetTypeHash(), Piece.Key)))
            {
                DrawBox(Renderer, Placed, Piece.BoundsMin, Piece.BoundsMax, Undrawn);
            }
        }
    }
}

void MWorldRenderer::DrawBox(MRenderer& Renderer, const FMatrix44& World, const FVector& Min, const FVector& Max, FColor Color)
{
    // Corner N takes X from Max when bit 0 is set, Y when bit 1 is, Z when bit 2 is; each edge joins two corners one bit apart
    FVector Corners[8];
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        Corners[Corner] = World.TransformPoint({(Corner & 1) != 0 ? Max.X : Min.X, (Corner & 2) != 0 ? Max.Y : Min.Y, (Corner & 4) != 0 ? Max.Z : Min.Z});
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
