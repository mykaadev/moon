#include "Rendering/Objects/MRenderer.h"

#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Meshes/Types/FMeshPose.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Rendering/Assets/AMaterialAsset.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LDetailRulesLibrary.h"
#include "Rendering/Libraries/LPosedDetailLibrary.h"
#include "Rendering/Libraries/LStaticMeshesLibrary.h"
#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Registries/MDetailRulesRegistry.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "World/Debug/Types/DebugTypes.h"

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
    Scene.Settings = Settings->GetSettings<FRenderSettings>();
    Scene.ViewStart = ViewStart;
    Scene.Detail = LDetailRulesLibrary::GetValues(*DetailRules, View);
    Scene.Instances = &GetInstanceScene(InstanceScene);
    for (const FRenderParticles& Particles : View.Particles)
    {
        Scene.ParticleTextures.Add(Particles.Image != nullptr ? Particles.Image->Image->TextureIndex : 0);
    }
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
    const uint32 Asked = GetAskedRules(Instance.RulesKey);
    if (!Instance.Pose.IsValid())
    {
        MInstanceScene::FPrimitive Moved = MInstanceScene::MakePrimitive(*Mesh, Part, Instance);
        Moved.Flags |= Asked;
        if (Instances.Move(Instance.Slot, *Mesh, Material.Get(), Part, Moved))
        {
            return;
        }
    }
    const TSharedPtr<const AStaticMeshAsset> Posed = Part == IndexNone ? FindPosedMesh(Instances, Mesh, Instance) : nullptr;
    const TSharedPtr<const AStaticMeshAsset> Drawn = Posed.IsValid() ? Posed : Mesh;
    const TArray<MInstanceScene::FMeshSection> Sections = MInstanceScene::MakeSections(*Drawn, Part, Material.Get());
    MInstanceScene::FPrimitive Primitive = MInstanceScene::MakePrimitive(*Drawn, Part, Instance);
    Primitive.Flags |= Asked;
    if (Asked == 0)
    {
        FDetailSubject Subject;
        Subject.Mesh = Mesh.Get();
        Subject.Material = Material.Get();
        Subject.bPosed = Posed.IsValid();
        for (const MInstanceScene::FMeshSection& Section : Sections)
        {
            Subject.bSways = Subject.bSways || Section.Wind.Sways();
        }
        Primitive.Flags |= static_cast<uint32>(DetailRules->Pick(Subject)) << MInstanceScene::RulesShift;
    }
    Instances.Set(Instance.Slot, Drawn, Material, Sections, Part, Primitive, Posed.IsValid() ? Instance.Pose : nullptr);
}

uint32 MRenderer::GetAskedRules(uint64 Key)
{
    if (Key == 0)
    {
        return 0;
    }
    const int32 Number = DetailRules->FindIndex(Key);
    if (Number == IndexNone)
    {
        if (!bToldNoRules)
        {
            bToldNoRules = true;
            LLogLibrary::Warning(LogRenderer, "An entity names detail rules that no module registers, so it gets those that fit it.");
        }
        return 0;
    }
    return MInstanceScene::FlagAskedRules | static_cast<uint32>(Number) << MInstanceScene::RulesShift;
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

    // With as few corners as it can have, until FitPoses knows who sees it
    return MakePosed(Mesh, bLevels, bLevels ? Mesh->CornerLevels.Num() - 1 : 0);
}

TSharedPtr<const AStaticMeshAsset> MRenderer::MakePosed(const TSharedPtr<const AStaticMeshAsset>& Rest, bool bLevels, int32 CornerLevel)
{
    TResult<TSharedPtr<const AStaticMeshAsset>> Made = LStaticMeshesLibrary::MakePosed(Rest, bLevels, CornerLevel);
    if (Made.IsError())
    {
        if (!bToldNoRoomForPose)
        {
            bToldNoRoomForPose = true;
            LLogLibrary::Warning(LogRenderer, "Some characters and cloths are drawn at rest or with less detail, as there is no room for their corners: {}", Made.GetError().Message);
        }
        return nullptr;
    }
    return Made.StealValue();
}

void MRenderer::FitPoses(MInstanceScene& Instances)
{
    ENGINE_TRACE_SCOPE("Render.FitPoses");
    TArray<FPosedView> Views;
    for (const FDrawPass& Pass : DrawList->Passes)
    {
        if (Pass.Scene.IsSet() && Pass.Scene.GetValue().Instances == &Instances)
        {
            Views.Add(LPosedDetailLibrary::MakeView(Pass.Scene.GetValue()));
        }
    }
    for (const int32 Slot : Instances.GetPosedSlots())
    {
        const MInstanceScene::FPrimitive& Primitive = Instances.GetPrimitives()[Slot];
        const FVector Center(Primitive.Sphere[0], Primitive.Sphere[1], Primitive.Sphere[2]);
        const float Radius = Primitive.Sphere[3] + Instances.GetSwayReach(Slot);
        const bool bCastsShadow = (Primitive.Flags & MInstanceScene::FlagCastsShadows) != 0;
        float Needed = LMathLibrary::MaxFloat;
        for (const FPosedView& View : Views)
        {
            const bool bWhole = View.Outlined.Contains(Primitive.Id);
            const FDetailValues& Values = View.Values[static_cast<int32>(MInstanceScene::GetRules(Primitive.Flags))];
            Needed = LMathLibrary::Min(Needed, bWhole ? 0.0f : LPosedDetailLibrary::GetNeededError(View, Values, Center, Radius, bCastsShadow));
        }
        const bool bSeen = Needed < LMathLibrary::MaxFloat;
        Instances.SetSeen(Slot, bSeen);
        const AStaticMeshAsset& Mesh = Instances.GetPosedMesh(Slot);
        if (!bSeen || !Mesh.bPosedLevels)
        {
            continue;
        }

        // In the mesh's own centimeters. A level with fewer corners comes a little late, so it does not go back and forth
        const float Own = Needed / LMathLibrary::Max(MInstanceScene::GetLargestScale(Primitive), 1.0e-6f);
        const int32 Level = LMeshDetailLibrary::PickCornerLevel(Mesh.Rest->CornerLevels, Own, Mesh.CornerLevel);
        if (Level != Mesh.CornerLevel)
        {
            if (const TSharedPtr<const AStaticMeshAsset> Fitting = MakePosed(Mesh.Rest, true, Level); Fitting.IsValid())
            {
                Instances.ChangePosedMesh(Slot, Fitting);
            }
        }
    }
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

void MRenderer::SetWindView(const FRenderWindView& Shown)
{
    if (FDrawScene* const Scene = FindScene(); Scene != nullptr)
    {
        Scene->WindView = Shown;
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
    Scene->ProbeBackground = DrawList->Passes.Last().Clear.Get(ClearColor);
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

void MRenderer::DrawArrow3D(const FVector& From, const FVector& To, FColor Color, float Thickness, const FDebugArrowHead& Head,
    EDepthTest DepthTest)
{
    if (FDrawShape* const Shape = AddShape(EShapeType::Arrow, 0, From, To, Color, Thickness, DepthTest))
    {
        Shape->HeadLength = Head.Length;
        Shape->HeadWidth = Head.Width;
        Shape->HeadRound = Head.Round;
    }
}

void MRenderer::DrawPoint3D(const FVector& At, FColor Color, float Size, EDepthTest DepthTest)
{
    AddShape(EShapeType::Point, 0, At, At, Color, Size, DepthTest);
}

void MRenderer::DrawPoint3D(const ATextureAsset& Texture, const FVector& At, float Size, FColor Tint, EDepthTest DepthTest)
{
    AddShape(EShapeType::Point, Texture.Image->TextureIndex, At, At, Tint, Size, DepthTest);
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

FDrawShape* MRenderer::AddShape(EShapeType Type, uint32 Texture, const FVector& From, const FVector& To, FColor Color,
    float Size, EDepthTest DepthTest)
{
    FDrawScene* const Scene = FindScene();
    if (Scene == nullptr)
    {
        return nullptr;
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
    return &Scene->Shapes.Last();
}
