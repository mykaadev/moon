#include "Rendering/MRenderer.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/MMaterial.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"

void MRenderer::StartScene(const FSceneView& View, int32 InstanceScene)
{
    const FViewportArea Area = GetViewport();
    const FVector2 Size = FVector2(FMath::Max(Area.Size.X, 1.0f), FMath::Max(Area.Size.Y, 1.0f));
    FDrawScene Scene;
    Scene.View = View;
    Scene.ViewProjection = View.GetViewProjection(Size);
    Scene.ViewportPosition = Area.Position;
    Scene.ViewportSize = Size;
    Scene.DeltaTime = FrameSeconds;
    Scene.bShadowCache = bShadowCache;
    Scene.bFastClouds = bFastClouds;
    Scene.bOcclusionCulling = bOcclusionCulling;
    Scene.bSelene = bSelene;
    Scene.bVisibilityBuffer = bVisibilityBuffer;
    Scene.bAntiAliasing = bAntiAliasing;
    Scene.SmoothingStart = SmoothingStart;
    Scene.MostClusters = MostClusters;
    Scene.LodError = LodError;
    Scene.Instances = &GetInstanceScene(InstanceScene);
    DrawList->Passes.Last().Scene = MoveTemp(Scene);
}

int32 MRenderer::CreateInstanceScene()
{
    for (int32 Index = 0; Index < InstanceScenes.Num(); ++Index)
    {
        if (!InstanceScenes[Index].IsValid())
        {
            InstanceScenes[Index] = MakeUnique<MInstanceScene>(NextSceneSerial++);
            return Index;
        }
    }
    InstanceScenes.Add(MakeUnique<MInstanceScene>(NextSceneSerial++));
    return InstanceScenes.Num() - 1;
}

void MRenderer::ReleaseInstanceScene(int32 Scene)
{
    ENGINE_CHECKF(
        InstanceScenes.IsValidIndex(Scene) && InstanceScenes[Scene].IsValid(), "There is no instance scene {}.", Scene);
    ReleasedScenes.Add(MoveTemp(InstanceScenes[Scene]));
}

void MRenderer::SetInstance(int32 Scene, const TSharedPtr<const MStaticMesh>& Mesh,
    const TSharedPtr<const MMaterial>& Material, const FRenderMesh& Instance)
{
    MInstanceScene& Instances = GetInstanceScene(Scene);
    ENGINE_CHECKF(Instance.Slot >= 0 && Mesh.IsValid(), "An instance needs a slot and a mesh.");

    // A part the mesh does not have draws nothing
    const int32 Part = Instance.PartKey != 0 ? Mesh->FindPart(Instance.PartKey) : IndexNone;
    if (Instance.PartKey != 0 && Part == IndexNone)
    {
        Instances.Remove(Instance.Slot);
        return;
    }
    const TArray<MInstanceScene::FMeshSection> Sections = MInstanceScene::MakeSections(*Mesh, Part, Material.Get());
    Instances.Set(Instance.Slot, Mesh, Material, Sections, MInstanceScene::MakePrimitive(*Mesh, Part, Instance));
}

void MRenderer::RemoveInstance(int32 Scene, int32 Slot)
{
    GetInstanceScene(Scene).Remove(Slot);
}

void MRenderer::ResetInstances(int32 Scene)
{
    GetInstanceScene(Scene).RemoveAll();
}

MInstanceScene& MRenderer::GetInstanceScene(int32 Scene)
{
    ENGINE_CHECKF(
        InstanceScenes.IsValidIndex(Scene) && InstanceScenes[Scene].IsValid(), "There is no instance scene {}.", Scene);
    return *InstanceScenes[Scene];
}

void MRenderer::SetOutline(FRenderOutline Outline)
{
    if (FDrawScene* const Scene = FindScene(); Scene != nullptr)
    {
        Scene->Outline = MoveTemp(Outline);
    }
}

void MRenderer::SetGrid(const FRenderGrid& Grid)
{
    if (FDrawScene* const Scene = FindScene(); Scene != nullptr)
    {
        Scene->Grid = Grid;
    }
}

void MRenderer::DrawLight(const FRenderLight& Light)
{
    FDrawScene* const Scene = FindScene();
    const float Brightest = FMath::Max(Light.Intensity.R, FMath::Max(Light.Intensity.G, Light.Intensity.B));
    if (Scene == nullptr || Brightest <= 0.0f || Light.Range <= 0.0f)
    {
        return;
    }
    FDrawLight Drawn;
    Drawn.Position = Light.Position - Scene->View.Eye;
    Drawn.Range = Light.Range;
    Drawn.Direction = Light.Direction;
    Drawn.CosOuter = Light.CosOuter;
    Drawn.Intensity = FVector(Light.Intensity.R, Light.Intensity.G, Light.Intensity.B);
    Drawn.CosInner = Light.CosInner;
    Scene->Lights.Add(Drawn);
}

uint32 MRenderer::RequestLightProbe(FVector2 Pixel)
{
    FDrawScene* const Scene = FindScene();
    if (Scene == nullptr)
    {
        return 0;
    }
    Scene->ProbePixel = Pixel;
    Scene->ProbeRequest = ++ProbeRequests;
    return Scene->ProbeRequest;
}

TOptional<FLightProbe> MRenderer::GetLightProbe(const MTexture* InTarget) const
{
    return Frames->GetLightProbe(InTarget != nullptr ? InTarget->Image.Get() : nullptr);
}

TOptional<FVector2> MRenderer::ProjectToScreen(const FVector& Point) const
{
    const FDrawScene* const Scene = FindScene();
    if (Scene == nullptr)
    {
        return {};
    }
    const TStaticArray<float, 4> Clip = Scene->ViewProjection.TransformPointToClip(Point - Scene->View.Eye);
    if (Clip[3] <= 0.0f)
    {
        return {};
    }
    return FVector2((Clip[0] / Clip[3] * 0.5f + 0.5f) * Scene->ViewportSize.X,
        (Clip[1] / Clip[3] * 0.5f + 0.5f) * Scene->ViewportSize.Y);
}

void MRenderer::DrawLine3D(const FVector& From, const FVector& To, FColor Color, float Thickness, EDepthTest DepthTest)
{
    AddShape(EShapeType::Line, 0, From, To, Color, Thickness, DepthTest);
}

void MRenderer::DrawPoint3D(const FVector& At, FColor Color, float Size, EDepthTest DepthTest)
{
    AddShape(EShapeType::Point, 0, At, At, Color, Size, DepthTest);
}

void MRenderer::DrawPoint3D(const MTexture& Texture, const FVector& At, float Size, FColor Tint, EDepthTest DepthTest)
{
    AddShape(EShapeType::Point, Texture.Image->TextureIndex, At, At, Tint, Size, DepthTest);
}

void MRenderer::DrawBillboard(
    const MTexture& Texture, const FVector& Center, float Size, FColor Tint, EDepthTest DepthTest)
{
    AddShape(EShapeType::Billboard, Texture.Image->TextureIndex, Center, Center, Tint, Size, DepthTest);
}

bool MRenderer::HasScene() const
{
    return FindScene() != nullptr;
}

FDrawScene* MRenderer::FindScene()
{
    return const_cast<FDrawScene*>(static_cast<const MRenderer*>(this)->FindScene());
}

const FDrawScene* MRenderer::FindScene() const
{
    if (DrawList->Passes.IsEmpty() || !DrawList->Passes.Last().Scene.IsSet())
    {
        return nullptr;
    }
    return &DrawList->Passes.Last().Scene.GetValue();
}

void MRenderer::AddShape(EShapeType Type, uint32 Texture, const FVector& From, const FVector& To, FColor Color,
    float Size, EDepthTest DepthTest)
{
    FDrawScene* const Scene = FindScene();
    if (Scene == nullptr)
    {
        return;
    }

    // Relative to the eye, as the scene's meshes are
    FDrawShape Shape;
    Shape.From = From - Scene->View.Eye;
    Shape.Size = Size;
    Shape.To = To - Scene->View.Eye;
    Shape.Color = Color.GetPacked();
    Shape.Type = Type;
    Shape.Texture = Texture;
    Shape.OnTop = DepthTest == EDepthTest::OnTop ? 1u : 0u;
    Scene->Shapes.Add(Shape);
}
