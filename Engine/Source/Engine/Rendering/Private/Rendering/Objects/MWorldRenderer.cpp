#include "Rendering/Objects/MWorldRenderer.h"

#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Rendering/Assets/AMaterialAsset.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LDebugShapesLibrary.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Libraries/LSpriteBatchesLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "Rendering/Types/FCameraView.h"
#include "Rendering/Types/FRenderFrame.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"

static constexpr FLogCategory LogWorldRenderer = FLogCategory("World");

MWorldRenderer::MWorldRenderer(SRenderAssetsSubsystem& InAssets, MAssetLoader& InLoader, MRenderer& InRenderer)
    : Assets(InAssets),
      Loader(InLoader),
      Renderer(InRenderer),
      InstanceScene(InRenderer.CreateInstanceScene())
{
}

MWorldRenderer::~MWorldRenderer()
{
    Renderer.ReleaseInstanceScene(InstanceScene);
}

void MWorldRenderer::SetEditRules(TFunction<bool(FEntity)> IsHidden, bool bDimInactive)
{
    Tracker.SetEditRules(MoveTemp(IsHidden), bDimInactive);
}

void MWorldRenderer::ApplyCamera(const FRenderFrame& Frame)
{
    if (!Frame.Camera.bValid)
    {
        return;
    }
    Renderer.SetCamera(LRenderFramesLibrary::GetPlaneView(Frame, Renderer.GetOutputSize()));
}

void MWorldRenderer::DrawMeshes(MWorld& World, const FRenderFrame& Frame, MWorld* Overlay)
{
    WarnOnRise(Frame.bSeveralSuns, bSeveralSuns,
        "The scene has several directional lights; only one lights it: the sun of its Sky, or the brightest without a Sky. Turn the others off or remove them.");
    WarnOnRise(Frame.bSeveralSkies, bSeveralSkies,
        "The scene has several sky lights; only the brightest lights it. Turn the others off or remove them.");
    if (!Frame.bScene)
    {
        return;
    }
    UpdateInstances(World, Frame.Alpha, Overlay);
    Renderer.StartScene(Frame.Scene, InstanceScene);
    if (!Frame.Outline.IsEmpty())
    {
        Renderer.SetOutline(Frame.Outline);
    }
    if (Frame.Grid.IsSet())
    {
        Renderer.SetGrid(Frame.Grid.GetValue());
    }
    DrawLights(Frame);
    if (Frame.bPartBoxes)
    {
        DrawPartBoxes(World);
    }
}

void MWorldRenderer::UpdateInstances(MWorld& World, float Alpha, MWorld* Overlay)
{
    // A reloaded asset is a new one that entities take; a moved origin moves every kept place
    if (Assets.GetReloads() != Reloads || World.GetOrigin() != Origin)
    {
        Reloads = Assets.GetReloads();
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
        if (const TSharedPtr<AStaticMeshAsset> Found = Assets.FindMesh(Mesh.Mesh))
        {
            LRenderFramesLibrary::AddMeshLights(Found->GetLights(), Mesh, Lights);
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
            LRenderViewsLibrary::DrawLightRange(Renderer, Light);
        }
    }
}

void MWorldRenderer::DrawPartBoxes(MWorld& World)
{
    // Part colors: a drawn part gets its own color, a missing name red, an undrawn part orange
    World.Each<CStaticMeshComponent, CTransformComponent>(
        [this](FEntity Entity, const CStaticMeshComponent& Mesh, const CTransformComponent& Transform)
    {
        const TSharedPtr<const FMeshData> Data =
            Mesh.bVisible && Entity.IsActive() ? Loader.FindMeshData(Mesh.Mesh) : nullptr;
        if (!Data.IsValid() || Data->Parts.IsEmpty())
        {
            return;
        }
        if (!Mesh.Part.IsEmpty())
        {
            const int32 Part = LMeshesLibrary::FindPart(*Data, Mesh.Part);
            const FMeshPart* const Piece = Data->Parts.IsValidIndex(Part) ? &Data->Parts[Part] : nullptr;
            const uint64 Key = LMeshesLibrary::GetPartKey(Mesh.Part);
            DrawBox(Transform.World, Piece != nullptr ? Piece->BoundsMin : Data->BoundsMin,
                Piece != nullptr ? Piece->BoundsMax : Data->BoundsMax,
                Piece != nullptr ? FColor::FromHsv(static_cast<float>(100 + Key % 180), 0.6f, 1.0f)
                                 : LRenderViewsLibrary::MissingPartColor);
            return;
        }

        const TSet<uint64> Drawn = GetDrawnParts(Entity, Mesh.Mesh);
        for (const FMeshPart& Piece : Data->Parts)
        {
            if (Data->Nodes.IsValidIndex(Piece.Node)
                && !Drawn.Contains(LMeshesLibrary::GetPartKey(Data->Nodes[Piece.Node].Name)))
            {
                const FTransform Rest = LMeshesLibrary::GetNodeTransform(*Data, Piece.Node) * Transform.World;
                DrawBox(Rest, Piece.BoundsMin, Piece.BoundsMax, LRenderViewsLibrary::UndrawnPartColor);
            }
        }
    });
}

TSet<uint64> MWorldRenderer::GetDrawnParts(FEntity Body, FAssetId Mesh)
{
    TSet<uint64> Drawn;
    TArray<FEntity> Under = Body.GetChildren();
    while (!Under.IsEmpty())
    {
        const FEntity Child = Under.Pop();
        const CStaticMeshComponent* const ChildMesh = Child.FindComponent<CStaticMeshComponent>();
        if (ChildMesh != nullptr && ChildMesh->Mesh == Mesh && !ChildMesh->Part.IsEmpty())
        {
            Drawn.Add(LMeshesLibrary::GetPartKey(ChildMesh->Part));
        }
        Under.Append(Child.GetChildren());
    }
    return Drawn;
}

void MWorldRenderer::DrawBox(const FTransform& World, const FVector& Min, const FVector& Max, FColor Color)
{
    // Corner N is high in X, Y, Z when bit 0, 1, 2 is set; each edge joins corners one bit apart
    const FVector Center = (Min + Max) * 0.5f;
    const FVector HalfSize = (Max - Min) * 0.5f;
    TStaticArray<FVector, 8> Corners;
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        Corners[Corner] = World.TransformPosition(Center + HalfSize.GetBoxCorner(Corner));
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
    // A mesh made in code is there at once, so one that replaces another leaves no gap
    TSharedPtr<AStaticMeshAsset> Found = Assets.FindMesh(Mesh.Mesh);
    if (!Found.IsValid())
    {
        Assets.RequestMesh(Mesh.Mesh);
        Found = Assets.FindMesh(Mesh.Mesh);
    }
    if (!Found.IsValid())
    {
        Renderer.RemoveInstance(InstanceScene, Mesh.Slot);
        Pending.Add(Mesh.Slot, Mesh);
        Lit.Remove(Mesh.Slot);
        return;
    }
    if (Mesh.PartKey != 0 && Found->FindPart(Mesh.PartKey) == IndexNone
        && !MissingParts.Contains(HashCombine(Mesh.Mesh.GetTypeHash(), Mesh.PartKey)))
    {
        MissingParts.Add(HashCombine(Mesh.Mesh.GetTypeHash(), Mesh.PartKey));
        const FAssetEntry* const Asset = Assets.GetRegistry().FindAsset(Mesh.Mesh);
        LLogLibrary::Warning(LogWorldRenderer, "An entity names a part that the mesh '{}' does not have, so it draws nothing.",
            Asset != nullptr ? Asset->File : Mesh.Mesh.ToString());
    }
    const TSharedPtr<AMaterialAsset> Material =
        Mesh.Material.IsValid() ? Assets.FindMaterial(Mesh.Material) : TSharedPtr<AMaterialAsset>();
    Renderer.SetInstance(InstanceScene, Found, Material, Mesh);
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

void MWorldRenderer::WarnOnRise(bool bNow, bool& bBefore, FStringView Message)
{
    if (bNow && !bBefore)
    {
        LLogLibrary::Warning(LogWorldRenderer, "{}", Message);
    }
    bBefore = bNow;
}

void MWorldRenderer::DrawSprites(const FRenderFrame& Frame)
{
    // Each run of sprites sharing a texture is one call, with tints and regions in the corners
    const TArray<FSpriteBatch> Batches = LSpriteBatchesLibrary::MakeBatches(Frame.Sprites);
    const FCameraView Camera = Renderer.GetCamera();
    const FVector2 OutputSize = Renderer.GetOutputSize();
    TArray<FRenderVertex> Vertices;
    TArray<int32> Indices;
    for (const FSpriteBatch& Batch : Batches)
    {
        const ATextureAsset* const Texture = FindTexture(Batch.Texture);
        if (Texture == nullptr)
        {
            continue;
        }
        Vertices.SetNum(0);
        Indices.SetNum(0);
        for (int32 Index = Batch.First; Index < Batch.First + Batch.Count; ++Index)
        {
            LSpriteBatchesLibrary::AddQuad(Vertices, Indices, Frame.Sprites[Index], Camera, OutputSize, Texture->GetSize());
        }
        Renderer.DrawTriangles(Texture, Vertices, Indices);
    }
    ENGINE_TRACE_COUNTER("Render.Sprites", Frame.Sprites.Num());
    ENGINE_TRACE_COUNTER("Render.SpriteBatches", Batches.Num());
}

const ATextureAsset* MWorldRenderer::FindTexture(FAssetId Id)
{
    // A texture that is not loaded yet is requested, and drawn once a worker has decoded it; one made in code at once
    if (const TSharedPtr<ATextureAsset> Texture = Assets.FindTexture(Id))
    {
        return Texture.Get();
    }
    Assets.RequestTexture(Id);
    return Assets.FindTexture(Id).Get();
}

void MWorldRenderer::DrawDebug(const FRenderFrame& Frame)
{
    for (const FDebugShape& Shape : Frame.DebugShapes)
    {
        LDebugShapesLibrary::Draw(Renderer, Frame.Plane, Shape);
    }
}
