#include "Rendering/MRenderer.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"

void MRenderer::StartScene(const FSceneView& View, int32 InstanceScene)
{
    FVector2 Position;
    FVector2 Size;
    GetViewport(Position, Size);
    Size = {FMath::Max(Size.X, 1.0f), FMath::Max(Size.Y, 1.0f)};
    DrawList->Passes.Last().Scene = FDrawScene{
        .View = View,
        .ViewProjection = GetViewProjection(View, Size),
        .ViewportPosition = Position,
        .ViewportSize = Size,
        .DeltaTime = FrameSeconds,
        .bShadowCache = bShadowCache,
        .bOcclusionCulling = bOcclusionCulling,
        .LodError = LodError,
        .Instances = &GetInstanceScene(InstanceScene),
        .Lights = {},
        .Shapes = {},
        .ProbePixel = {},
        .ProbeRequest = 0,
    };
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

void MRenderer::SetInstance(int32 Scene, const TSharedPtr<const MStaticMesh>& Mesh, const FRenderMesh& Instance)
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
    const TArray<MInstanceScene::FMeshSection> Sections = MInstanceScene::MakeSections(*Mesh, Part);
    Instances.Set(Instance.Slot, Mesh, Sections,
        MInstanceScene::MakePrimitive(*Mesh, Part, Instance.Transform, Instance.Tint, Instance.bCastShadows,
            Instance.EmissiveScale, Instance.Cell, Instance.bMoved, Instance.Id));
}

void MRenderer::RemoveInstance(int32 Scene, int32 Slot)
{
    GetInstanceScene(Scene).Remove(Slot);
}

void MRenderer::ResetInstances(int32 Scene)
{
    GetInstanceScene(Scene).RemoveAll();
}

MInstanceScene& MRenderer::GetInstanceScene(int32 Scene) const
{
    ENGINE_CHECKF(
        InstanceScenes.IsValidIndex(Scene) && InstanceScenes[Scene].IsValid(), "There is no instance scene {}.", Scene);
    return *InstanceScenes[Scene];
}

FMatrix44 MRenderer::GetViewProjection(const FSceneView& View, FVector2 ViewportSize)
{
    // Without perspective, depth reaches both ways around the eye
    static constexpr float OrthographicDepth = 1000000.0f;
    FMatrix44 Projection;
    if (View.Projection == ECameraProjection::Perspective)
    {
        const float Aspect = FMath::Max(ViewportSize.X, 1.0f) / FMath::Max(ViewportSize.Y, 1.0f);
        Projection =
            FMatrix44::Perspective(FMath::DegreesToRadians(View.FieldOfView), Aspect, FMath::Max(View.NearClip, 0.01f));
    }
    else
    {
        const FVector2 Shown = GetShownSize(View, ViewportSize, 0.0f);
        Projection = FMatrix44::Orthographic(Shown.X, Shown.Y, -OrthographicDepth, OrthographicDepth);
    }

    // Drawing is relative to the eye, so places far from the world's origin keep their precision
    return Projection * FMatrix44::View(FVector::Zero(), View.Rotation);
}

FVector2 MRenderer::GetShownSize(const FSceneView& View, FVector2 ViewportSize, float Depth)
{
    const float Aspect = FMath::Max(ViewportSize.X, 1.0f) / FMath::Max(ViewportSize.Y, 1.0f);
    if (View.Projection == ECameraProjection::Perspective)
    {
        const float Height = 2.0f * Depth * FMath::Tan(FMath::DegreesToRadians(View.FieldOfView) * 0.5f);
        return {Height * Aspect, Height};
    }

    // Without perspective, the view's shorter side shows ViewSize
    const float Shorter = FMath::Max(View.ViewSize, 1.0f);
    return Aspect >= 1.0f ? FVector2{Shorter * Aspect, Shorter} : FVector2{Shorter, Shorter / Aspect};
}

void MRenderer::DrawLight(const FRenderLight& Light)
{
    FDrawScene* const Scene = FindScene();
    const float Brightest = FMath::Max(Light.Intensity.R, FMath::Max(Light.Intensity.G, Light.Intensity.B));
    if (Scene == nullptr || Brightest <= 0.0f || Light.Range <= 0.0f)
    {
        return;
    }
    const FVector Relative = Light.Position - Scene->View.Eye;
    Scene->Lights.Add(FDrawLight{
        .Position = {Relative.X, Relative.Y, Relative.Z},
        .Range = Light.Range,
        .Direction = {Light.Direction.X, Light.Direction.Y, Light.Direction.Z},
        .CosOuter = Light.CosOuter,
        .Intensity = {Light.Intensity.R, Light.Intensity.G, Light.Intensity.B},
        .CosInner = Light.CosInner,
    });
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
    float Clip[4];
    Scene->ViewProjection.TransformPoint(Point - Scene->View.Eye, Clip);
    if (Clip[3] <= 0.0f)
    {
        return {};
    }
    return FVector2{(Clip[0] / Clip[3] * 0.5f + 0.5f) * Scene->ViewportSize.X,
        (Clip[1] / Clip[3] * 0.5f + 0.5f) * Scene->ViewportSize.Y};
}

void MRenderer::DrawLine3D(const FVector& From, const FVector& To, FColor Color, float Thickness, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Line, 0, From, To, Color, Thickness, DepthTest);
}

void MRenderer::DrawPoint3D(const FVector& At, FColor Color, float Size, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Point, 0, At, At, Color, Size, DepthTest);
}

void MRenderer::DrawPoint3D(const MTexture& Texture, const FVector& At, float Size, FColor Tint, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Point, Texture.Image->TextureIndex, At, At, Tint, Size, DepthTest);
}

void MRenderer::DrawBillboard(
    const MTexture& Texture, const FVector& Center, float Size, FColor Tint, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Billboard, Texture.Image->TextureIndex, Center, Center, Tint, Size, DepthTest);
}

bool MRenderer::HasScene() const
{
    return FindScene() != nullptr;
}

FDrawScene* MRenderer::FindScene() const
{
    if (DrawList->Passes.IsEmpty() || !DrawList->Passes.Last().Scene.IsSet())
    {
        return nullptr;
    }
    return &DrawList->Passes.Last().Scene.GetValue();
}

void MRenderer::AddShape(EShapeKind Kind, uint32 Texture, const FVector& From, const FVector& To, FColor Color,
    float Size, EDepthTest DepthTest)
{
    FDrawScene* const Scene = FindScene();
    if (Scene == nullptr)
    {
        return;
    }

    // Relative to the eye, as the scene's meshes are
    const FVector RelativeFrom = From - Scene->View.Eye;
    const FVector RelativeTo = To - Scene->View.Eye;
    Scene->Shapes.Add(FDrawShape{
        .From = {RelativeFrom.X, RelativeFrom.Y, RelativeFrom.Z},
        .Size = Size,
        .To = {RelativeTo.X, RelativeTo.Y, RelativeTo.Z},
        .Color = Color.ToPacked(),
        .Kind = Kind,
        .Texture = Texture,
        .OnTop = DepthTest == EDepthTest::OnTop ? 1u : 0u,
        .Unused = 0,
    });
}
