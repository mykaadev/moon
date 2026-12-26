#include "Rendering/Objects/MRenderer.h"

#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Meshes/Types/FMeshPose.h"
#include "Rendering/Assets/AMaterialAsset.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LStaticMeshesLibrary.h"
#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"

static constexpr FLogCategory LogRenderer = FLogCategory("Rendering");

void MRenderer::StartScene(const FSceneView& View, int32 InstanceScene)
{
    const FViewportArea Area = GetViewport();
    const FVector2 Size = FVector2(LMathLibrary::Max(Area.Size.X, 1.0f), LMathLibrary::Max(Area.Size.Y, 1.0f));
    FDrawScene Scene;
    Scene.View = View;
    Scene.ViewProjection = View.GetViewProjection(Size);
    Scene.ViewportPosition = Area.Position;
    Scene.ViewportSize = Size;
    Scene.DeltaTime = FrameSeconds;
    Scene.bShadowCache = bShadowCache;
    Scene.bFastClouds = bFastClouds;
    Scene.bOcclusionCulling = bOcclusionCulling;
    Scene.bVisibilityBuffer = bVisibilityBuffer;
    Scene.bAntiAliasing = bAntiAliasing;
    Scene.SmoothingStart = SmoothingStart;
    Scene.MostClusters = MostClusters;
    Scene.DetailError = DetailError;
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

void MRenderer::SetInstance(int32 Scene, const TSharedPtr<const AStaticMeshAsset>& Mesh,
    const TSharedPtr<const AMaterialAsset>& Material, const FRenderMesh& Instance)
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
    const TSharedPtr<const AStaticMeshAsset> Posed = Part == IndexNone ? FindPosedMesh(Instances, Mesh, Instance) : nullptr;
    const TSharedPtr<const AStaticMeshAsset> Drawn = Posed.IsValid() ? Posed : Mesh;
    const TArray<MInstanceScene::FMeshSection> Sections = MInstanceScene::MakeSections(*Drawn, Part, Material.Get());
    Instances.Set(Instance.Slot, Drawn, Material, Sections, MInstanceScene::MakePrimitive(*Drawn, Part, Instance),
        Posed.IsValid() ? Instance.Pose : nullptr);
}

TSharedPtr<const AStaticMeshAsset> MRenderer::FindPosedMesh(
    const MInstanceScene& Instances, const TSharedPtr<const AStaticMeshAsset>& Mesh, const FRenderMesh& Instance)
{
    // A pose of the same mesh as it was before it was read again does not fit it
    const FMeshPose* const Pose = Instance.Pose.Get();
    const bool bFits = Pose != nullptr
        && (Pose->Corners.IsEmpty() ? Mesh->BoneCount != 0 && Pose->Bones.Num() == Mesh->BoneCount : Pose->Corners.Num() == Mesh->CornerCount);
    if (!bFits || Pose->Mesh->Vertices.Num() != Mesh->CornerCount)
    {
        return nullptr;
    }
    const bool bLevels = Pose->Corners.IsEmpty();
    const TSharedPtr<const AStaticMeshAsset> Found = Instances.FindPosed(Instance.Slot, Mesh.Get());
    if (Found.IsValid() && Found->bPosedLevels == bLevels)
    {
        return Found;
    }
    TUniquePtr<AStaticMeshAsset> Made(new AStaticMeshAsset(*Store));
    if (const TResult<void> Filled = LStaticMeshesLibrary::FillPosed(*Made, Mesh, bLevels); Filled.IsError())
    {
        if (!bToldNoRoomForPose)
        {
            bToldNoRoomForPose = true;
            LLogLibrary::Warning(LogRenderer, "Some characters and cloths are drawn at rest, as there is no room for their corners: {}", Filled.GetError().Message);
        }
        return nullptr;
    }
    return TSharedPtr<const AStaticMeshAsset>(MoveTemp(Made));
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
    const float Brightest = LMathLibrary::Max(Light.Intensity.R, LMathLibrary::Max(Light.Intensity.G, Light.Intensity.B));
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

TOptional<FLightProbe> MRenderer::GetLightProbe(const ATextureAsset* InTarget) const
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

void MRenderer::DrawPoint3D(const ATextureAsset& Texture, const FVector& At, float Size, FColor Tint, EDepthTest DepthTest)
{
    AddShape(EShapeType::Point, Texture.Image->TextureIndex, At, At, Tint, Size, DepthTest);
}

void MRenderer::DrawBillboard(
    const ATextureAsset& Texture, const FVector& Center, float Size, FColor Tint, EDepthTest DepthTest)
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
