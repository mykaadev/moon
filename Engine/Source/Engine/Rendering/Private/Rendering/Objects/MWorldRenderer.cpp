#include "Rendering/Objects/MWorldRenderer.h"

#include "Assets/Images/Types/FImage.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Rendering/Assets/AMaterialAsset.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LDebugShapesLibrary.h"
#include "Rendering/Libraries/LFlatLightsLibrary.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Libraries/LSpriteBatchesLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "Rendering/Types/FCameraView.h"
#include "Rendering/Types/FFlatSprites.h"
#include "Rendering/Types/FRenderFrame.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"
#include "World/Solids/Objects/MWorldSolids.h"

#include <tuple>

static constexpr FLogCategory LogWorldRenderer = FLogCategory("World");

// Particles that are meshes have numbers from here on, which no entity has
static constexpr uint32 FirstParticle = 1u << 31;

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
    WarnOnRise(Frame.Found.SunCount > 1, bSeveralSuns,
        "The scene has several directional lights; only one lights it: the sun of its Sky, or the brightest without a Sky. Turn the others off or remove them.");
    WarnOnRise(Frame.Found.SkyCount > 1, bSeveralSkies,
        "The scene has several sky lights; only the brightest lights it. Turn the others off or remove them.");
    if (!Frame.bScene)
    {
        return;
    }
    UpdateInstances(World, Frame, Overlay);
    FSceneView View = Frame.Scene;
    TakeParticles(Frame, View.Particles);
    Renderer.StartScene(View, InstanceScene);
    if (!Frame.Outline.IsEmpty())
    {
        Renderer.SetOutline(Frame.Outline);
    }
    if (Frame.Grid.IsSet())
    {
        Renderer.SetGrid(Frame.Grid.GetValue());
    }
    Renderer.SetWindView(Frame.WindView);
    DrawLights(Frame);
    if (Frame.bPartBoxes)
    {
        DrawPartBoxes(World);
    }
}

void MWorldRenderer::UpdateInstances(MWorld& World, const FRenderFrame& Frame, MWorld* Overlay)
{
    ENGINE_TRACE_SCOPE("Render.Instances");

    // A reloaded asset is a new one that entities take; a moved origin moves every kept place
    if (Assets.GetReloads() != Reloads || World.GetOrigin() != Origin)
    {
        Reloads = Assets.GetReloads();
        Origin = World.GetOrigin();
        Tracker.Reset();
    }
    Sets.Clear();
    TArray<int32> Removed;
    if (Tracker.Gather(World, Frame.Alpha, Sets, Removed, Overlay))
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
    SendMeshParticles(Frame);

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

void MWorldRenderer::SendMeshParticles(const FRenderFrame& Frame)
{
    ENGINE_TRACE_SCOPE("Render.MeshParticles");
    for (const FRenderParticles& Particles : Frame.Scene.Particles)
    {
        if (!Particles.Meshes.IsValid())
        {
            continue;
        }
        const FRenderParticleMeshes& Meshes = *Particles.Meshes;
        const TSharedPtr<AStaticMeshAsset> Asset = Assets.FindMesh(Meshes.Mesh);
        if (!Asset.IsValid())
        {
            Assets.RequestMesh(Meshes.Mesh);
            continue;
        }

        // Whatever size it was made in, its longest side is as long as the particle says, and its middle is where the particle is
        const FVector Sides = Asset->GetBoundsMax() - Asset->GetBoundsMin();
        const FVector Middle = (Asset->GetBoundsMin() + Asset->GetBoundsMax()) * 0.5f;
        const float ToSize = 1.0f / LMathLibrary::Max(LMathLibrary::Max(Sides.X, LMathLibrary::Max(Sides.Y, Sides.Z)), 1.0e-3f);
        const TArray<FRenderParticle>& Each = *Particles.Each;
        const TSharedPtr<AMaterialAsset> Material = Meshes.Material.IsValid() ? Assets.FindMaterial(Meshes.Material) : TSharedPtr<AMaterialAsset>();
        FRenderMesh Mesh;
        Mesh.Mesh = Meshes.Mesh;
        Mesh.Material = Meshes.Material;
        Mesh.bCastShadows = Meshes.bCastShadows;
        Mesh.EmissiveScale = Meshes.EmissiveScale;
        for (int32 Index = 0; Index < Meshes.Ids.Num(); ++Index)
        {
            const FRenderParticle& Particle = Each[Index];
            if (Particle.Size <= 0.0f)
            {
                continue;
            }
            bool bNew = false;
            Mesh.Slot = Tracker.PlaceParticle(Meshes.Emitter, Meshes.Ids[Index], bNew);
            Mesh.Transform.Rotation = Particle.GetRotation();
            Mesh.Transform.Scale = FVector::One() * (Particle.Size * ToSize);
            Mesh.Transform.Location = Particle.Position - Mesh.Transform.Rotation.RotateVector(Middle * Mesh.Transform.Scale);
            Mesh.Tint = FColor(static_cast<uint8>(Particle.Color & 0xFF), static_cast<uint8>((Particle.Color >> 8) & 0xFF), static_cast<uint8>((Particle.Color >> 16) & 0xFF));
            Mesh.bMoved = !bNew;
            Mesh.Id = FirstParticle | (static_cast<uint32>(HashCombine(static_cast<uint64>(Meshes.Emitter), static_cast<uint64>(Meshes.Ids[Index]))) & (FirstParticle / 2 - 1));
            Renderer.SetInstance(InstanceScene, Asset, Material, Mesh);
        }
    }
    TArray<int32> Gone;
    Tracker.DropParticles(Gone);
    for (const int32 Slot : Gone)
    {
        Renderer.RemoveInstance(InstanceScene, Slot);
    }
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
        if (Frame.bLightRanges && !Frame.Plane.bFlat)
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

void MWorldRenderer::TakeParticles(const FRenderFrame& Frame, TArray<FRenderParticles>& Particles)
{
    // Those in the 2D scene are drawn among its sprites; those whose texture is not loaded yet wait for it
    if (Frame.bFlatEffects)
    {
        Particles.Clear();
        return;
    }
    Particles.RemoveAll([this](FRenderParticles& Each)
    {
        if (Each.Meshes.IsValid())
        {
            return true;
        }
        Each.Image = Each.Texture.IsValid() ? Assets.TakeSceneTexture(Each.Texture).Get() : nullptr;
        return Each.Texture.IsValid() && Each.Image == nullptr;
    });
}

bool MWorldRenderer::LightSprites(MWorld& World, const FRenderFrame& Frame, const FCameraView& Camera)
{
    const bool bLit = LFlatLightsLibrary::AreLit(Frame);
    if (!bLit && !Frame.FlatFog.IsSet())
    {
        return false;
    }
    ENGINE_TRACE_SCOPE("Render.FlatLights");

    // The box of the plane that the view sees. One that looks past the plane sees far, and light is not looked for beyond that
    static constexpr float Farthest = 100000.0f;
    const FVector2 Size = Renderer.GetOutputSize();
    const FVector2 Eye = Frame.Plane.ToPlane(Camera.Location);
    FVector2 Min = Eye;
    FVector2 Max = Eye;
    for (const FVector2 Corner : {FVector2(), FVector2(Size.X, 0.0f), Size, FVector2(0.0f, Size.Y)})
    {
        const FVector Start = Camera.GetRayStart(Corner, Size);
        const FVector Way = Camera.GetRayDirection(Corner, Size);
        const float Toward = Frame.Plane.GetDepth(Way);
        const float Distance = LMathLibrary::Abs(Toward) > 1.0e-4f ? -Frame.Plane.GetDepth(Start) / Toward : -1.0f;
        const FVector2 Seen = Frame.Plane.ToPlane(Start + Way * (Distance >= 0.0f || Camera.bOrthographic ? LMathLibrary::Clamp(Distance, -Farthest, Farthest) : Farthest));
        Min = FVector2(LMathLibrary::Min(Min.X, Seen.X), LMathLibrary::Min(Min.Y, Seen.Y));
        Max = FVector2(LMathLibrary::Max(Max.X, Seen.X), LMathLibrary::Max(Max.Y, Seen.Y));
    }

    FFlatLights Lights = LFlatLightsLibrary::Make(Frame, Min, Max);
    if (!bLit)
    {
        Renderer.SetFlatLights(Lights, Camera);
        return true;
    }
    if (!Lights.Closeness.IsEmpty())
    {
        FVector2 Low = Min;
        FVector2 High = Max;
        for (const FFlatLight& Light : Lights.Each)
        {
            const FVector2 Reach = FVector2(Light.Range, Light.Range);
            Low = FVector2(LMathLibrary::Min(Low.X, Light.Position.X - Reach.X), LMathLibrary::Min(Low.Y, Light.Position.Y - Reach.Y));
            High = FVector2(LMathLibrary::Max(High.X, Light.Position.X + Reach.X), LMathLibrary::Max(High.Y, Light.Position.Y + Reach.Y));
        }
        TArray<FSolidBody> Bodies;
        World.GetSolids().AddBodies(World, Frame.Plane.FromPlane(Low), Frame.Plane.FromPlane(High), Bodies);
        LFlatLightsLibrary::AddShadows(Bodies, Frame.Alpha, Lights);
        ENGINE_TRACE_COUNTER("Render.FlatBodies", Bodies.Num());
    }

    // The exposure follows the light of what is seen, as that of a 3D scene does
    const FExposureSettings& Exposure = Frame.Scene.Exposure;
    float Ev = Exposure.ExposureValue;
    if (Exposure.bAutomatic)
    {
        const float Wanted = LMathLibrary::Clamp(LFlatLightsLibrary::Measure(Lights, Min, Max), Exposure.MinimumExposureValue,
            LMathLibrary::Max(Exposure.MinimumExposureValue, Exposure.MaximumExposureValue));
        const float* const Before = FlatExposures.Find(Renderer.GetRenderTarget());
        Ev = Before != nullptr ? LMathLibrary::Lerp(*Before, Wanted, 1.0f - LMathLibrary::Exp(-Renderer.GetFrameSeconds() * Exposure.AdaptationSpeed)) : Wanted;
        FlatExposures.Add(Renderer.GetRenderTarget(), Ev);
    }
    Lights.Exposure = LFlatLightsLibrary::GetScale(Ev - Exposure.Compensation);
    Renderer.SetFlatLights(Lights, Camera);
    ENGINE_TRACE_COUNTER("Render.FlatLights", Lights.Each.Num());
    return true;
}

void MWorldRenderer::DrawSprites(const FRenderFrame& Frame)
{
    const TArrayView<const FRenderSprite> Sprites = Frame.Sprites;
    FFlatSprites Among;
    Among.Count = Sprites.Num();
    Among.GetOrder = [Sprites](int32 Index) { return Sprites[Index].DrawOrder; };
    Among.Draw = [this, Sprites](int32 First, int32 Many) { DrawSpriteRun(Sprites.Slice(First, Many)); };
    DrawFlat(Frame, Among);
}

void MWorldRenderer::DrawFlat(const FRenderFrame& Frame, const FFlatSprites& Sprites)
{
    // Every part that is no sprite draws itself. Of one order, tiles are under the sprites, water is over them, and effects are over both
    enum class EPlace : uint8
    {
        Tiles,
        Water,
        Effects,
    };
    struct FPart final
    {
        int32 DrawOrder = 0;
        EPlace Place = EPlace::Tiles;

        /** Makes those of one order and place the same in every frame */
        uint32 Number = 0;
        TFunction<void()> Draw;
    };
    TArray<FPart> Parts;
    const auto Add = [&Parts](int32 DrawOrder, EPlace Place, uint32 Number, TFunction<void()> Draw)
    {
        FPart& Part = Parts.Emplace();
        Part.DrawOrder = DrawOrder;
        Part.Place = Place;
        Part.Number = Number;
        Part.Draw = MoveTemp(Draw);
    };
    const FCameraView& Camera = Renderer.GetCamera();
    for (const FRenderTiles& Tiles : Frame.Scene.Tiles)
    {
        Add(Tiles.DrawOrder, EPlace::Tiles, Tiles.Entity.GetNumber(), [this, &Tiles, &Camera] { DrawTiles(Tiles, Camera); });
    }
    for (const FRenderFlatWater& Water : Frame.Scene.Waters)
    {
        Add(Water.DrawOrder, EPlace::Water, Water.Entity.GetNumber(), [this, &Water, &Camera, &Frame] { Renderer.DrawWater(Water, Camera, Frame.Scene.Time); });
    }
    for (const FRenderParticles& Particles : Frame.Scene.Particles)
    {
        // Particles that are meshes are drawn with the meshes of the scene
        if (Frame.bFlatEffects && !Particles.Meshes.IsValid())
        {
            Add(Particles.DrawOrder, EPlace::Effects, 0, [this, &Particles, &Frame] { DrawFlatParticles(Particles, Frame.Plane); });
        }
    }
    Parts.StableSort([](const FPart& Left, const FPart& Right)
    {
        return std::tie(Left.DrawOrder, Left.Place, Left.Number) < std::tie(Right.DrawOrder, Right.Place, Right.Number);
    });
    int32 Drawn = 0;
    const auto DrawUntil = [&Sprites, &Drawn](int32 End)
    {
        if (End > Drawn)
        {
            Sprites.Draw(Drawn, End - Drawn);
            Drawn = End;
        }
    };
    for (const FPart& Part : Parts)
    {
        int32 End = Drawn;
        while (End < Sprites.Count && Sprites.GetOrder(End) < Part.DrawOrder + (Part.Place == EPlace::Tiles ? 0 : 1))
        {
            ++End;
        }
        DrawUntil(End);
        Part.Draw();
    }
    DrawUntil(Sprites.Count);
}

void MWorldRenderer::DrawTiles(const FRenderTiles& Tiles, const FCameraView& Camera)
{
    if (const ATextureAsset* const Texture = Tiles.Texture.IsValid() ? FindTexture(Tiles.Texture) : nullptr)
    {
        Renderer.DrawTiles(*Texture, Tiles, Camera, MakeLook(*Texture, Tiles.bLit, Tiles.Fog));
    }
}

void MWorldRenderer::DrawFlatParticles(const FRenderParticles& Particles, const FScenePlane& Plane)
{
    const ATextureAsset* const Texture = Particles.Texture.IsValid() ? FindTexture(Particles.Texture) : FindDot();
    if (Texture == nullptr || !Particles.Each.IsValid() || Particles.Each->IsEmpty())
    {
        return;
    }
    TArray<FRenderVertex> Vertices;
    TArray<int32> Indices;
    LSpriteBatchesLibrary::AddParticles(Vertices, Indices, Particles, Plane, Renderer.GetCamera(), Renderer.GetOutputSize());
    FFlatLook Look = MakeLook(*Texture, Particles.bLit, Particles.Fog);
    Look.bAdds = Particles.bAdds;
    Renderer.DrawTriangles(Texture, Vertices, Indices, Look);
}

const ATextureAsset* MWorldRenderer::FindDot()
{
    if (!Dot.IsValid())
    {
        // The same dot that the particles' shader draws in a 3D scene
        static constexpr int32 Across = 64;
        FImage Image;
        Image.Width = Across;
        Image.Height = Across;
        Image.Pixels.SetNum(Across * Across * 4, 255);
        for (int32 Pixel = 0; Pixel < Across * Across; ++Pixel)
        {
            const float X = (static_cast<float>(Pixel % Across) + 0.5f) / (Across * 0.5f) - 1.0f;
            const float Y = (static_cast<float>(Pixel / Across) + 0.5f) / (Across * 0.5f) - 1.0f;
            const float Inside = LMathLibrary::Max(1.0f - X * X - Y * Y, 0.0f);
            Image.Pixels[Pixel * 4 + 3] = static_cast<uint8>(Inside * Inside * 255.0f + 0.5f);
        }
        TResult<TUniquePtr<ATextureAsset>> Made = Renderer.CreateTexture(Image, "Dot");
        ENGINE_CHECKF(Made.IsOk(), "{}", Made.GetError().Message);
        Dot = Made.StealValue();
    }
    return Dot.Get();
}

void MWorldRenderer::DrawSpriteRun(TArrayView<const FRenderSprite> Sprites)
{
    // Each run of sprites sharing a texture is one call, with tints and regions in the corners
    const TArray<FSpriteBatch> Batches = LSpriteBatchesLibrary::MakeBatches(Sprites);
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
            LSpriteBatchesLibrary::AddSprite(Vertices, Indices, Sprites[Index], Camera, OutputSize, Texture->GetSize());
        }
        Renderer.DrawTriangles(Texture, Vertices, Indices, MakeLook(*Texture, Batch.bLit, Batch.Fog));
    }
    ENGINE_TRACE_COUNTER("Render.Sprites", Sprites.Num());
    ENGINE_TRACE_COUNTER("Render.SpriteBatches", Batches.Num());
}

FFlatLook MWorldRenderer::MakeLook(const ATextureAsset& Texture, bool bLit, float Fog)
{
    FFlatLook Look;
    Look.NormalMap = bLit && Texture.GetNormalMap().IsValid() ? FindTexture(Texture.GetNormalMap()) : nullptr;
    Look.bLit = bLit;
    Look.Fog = Fog;
    return Look;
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
    if (Frame.bLightRanges && Frame.Plane.bFlat)
    {
        for (const FRenderLight& Light : Frame.Lights)
        {
            LRenderViewsLibrary::DrawFlatLightRange(Renderer, Frame.Plane, Light);
        }
    }
    for (const FDebugShape& Shape : Frame.DebugShapes)
    {
        LDebugShapesLibrary::Draw(Renderer, Frame.Plane, Shape);
    }
}
