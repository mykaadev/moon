#include "Views/MPreviewScene.h"

#include "Application/MApplication.h"
#include "Assets/MAssetLoader.h"
#include "Clips/Components/ClipComponents.h"
#include "Components/Data/Components.h"
#include "Debug/Library/FDebugLines.h"
#include "Meshes/Library/FMeshPoses.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Rendering/MWorldRenderer.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "Views/Library/FEditorViews.h"
#include "World/MWorld.h"

// Behind the model, near black as the scene view's
static constexpr FColor BackgroundColor = FColor::FromHex(0x0B0D11);

// From where the view looks at first, in degrees: at the front of a model, a little from its side and from above
static constexpr float FirstYaw = 150.0f;
static constexpr float FirstPitch = 10.0f;

// The room for limbs that reach out of the box around the model at rest, as a share of the box
static constexpr float Room = 1.25f;

// How strongly the ground shows, and how wide the lines between bones are in points
static constexpr uint8 GridAlpha = 110;
static constexpr float BoneWidth = 2.0f;

MPreviewScene::MPreviewScene(MApplication& InApplication)
    : Application(InApplication)
    , World(MWorld::Create())
{
    FEditorViewPose First;
    First.View = EEditorView::Perspective;
    First.Yaw = FirstYaw;
    First.Pitch = FirstPitch;
    View.MoveTo(First);
}

MPreviewScene::~MPreviewScene() = default;

void MPreviewScene::ShowMesh(FAssetId Mesh, FAssetId Material)
{
    if (Mesh.IsValid())
    {
        Application.GetSubsystem<MRenderAssets>().RequestMesh(Mesh);
        Application.GetSubsystem<MAssetLoader>().RequestMeshData(Mesh);
    }
    if (Mesh == Shown && Material == Dress)
    {
        return;
    }
    if (Mesh != Shown)
    {
        Pose.Reset();
        FittedSize = FVector();
    }
    Shown = Mesh;
    Dress = Material;
    World = MWorld::Create();
    const MEntity Entity = World->CreateEntity("Model");
    Entity.AddComponent<FTransformComponent>();
    FStaticMeshComponent& Model = Entity.AddComponent<FStaticMeshComponent>();
    Model.Mesh = Mesh;
    Model.Material = Material;
    if (Pose.IsValid())
    {
        Entity.AddComponent<FPoseComponent>().Pose = Pose;
    }
    World->RefreshTransforms();
}

void MPreviewScene::SetPose(const TSharedPtr<const FMeshPose>& InPose)
{
    if (Pose == InPose)
    {
        return;
    }
    Pose = InPose;
    TArray<MEntity> Models;
    World->Each<FStaticMeshComponent>([&Models](MEntity Entity, const FStaticMeshComponent&) { Models.Add(Entity); });
    for (const MEntity Entity : Models)
    {
        if (Pose.IsValid())
        {
            Entity.FindOrAddComponent<FPoseComponent>().Pose = Pose;
        }
        else if (Entity.HasComponent<FPoseComponent>())
        {
            Entity.RemoveComponent<FPoseComponent>();
        }
    }
}

void MPreviewScene::Draw(const SUICanvas& Canvas)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    Density = SUI::GetPixelDensity();
    PictureSize = Canvas.GetSize() * Density;
    BoneColor = Colors.Warning;
    GridColor = Colors.TextFaint;
    bDrawn = true;
    Fit(false);
    if (Picture.IsValid())
    {
        Canvas.Image(Picture->GetUITextureId(), FVector2::Zero(), Canvas.GetSize());
    }
    else
    {
        Canvas.FillRect(FVector2::Zero(), Canvas.GetSize(), BackgroundColor);
    }
    HandleMouse(Canvas);
}

void MPreviewScene::HandleMouse(const SUICanvas& Canvas)
{
    const FVector2 Delta = Canvas.GetMouseDelta() * Density;
    if (Canvas.IsDragging(EUIMouseButton::Left))
    {
        View.Orbit(Delta, View.GetPose().Target);
    }
    if (Canvas.IsDragging(EUIMouseButton::Right) || Canvas.IsDragging(EUIMouseButton::Middle))
    {
        View.Pan(Delta, PictureSize);
    }
    if (!Canvas.IsHovered())
    {
        return;
    }
    if (const float Wheel = Canvas.GetWheel(); Wheel != 0.0f)
    {
        View.Zoom(Wheel, Canvas.GetMousePosition() * Density, PictureSize);
    }
    SUI::HoldShortcut("F");
    if (SUI::IsShortcutPressed("F"))
    {
        Fit(true);
    }
}

void MPreviewScene::Fit(bool bAgain)
{
    const TSharedPtr<const FMeshData> Mesh = Shown.IsValid() ? Application.GetSubsystem<MAssetLoader>().FindMeshData(Shown) : nullptr;
    if (!Mesh.IsValid() || PictureSize.X < 1.0f || PictureSize.Y < 1.0f)
    {
        return;
    }
    const FVector Size = Mesh->BoundsMax - Mesh->BoundsMin;
    if (Size != FittedSize || bAgain)
    {
        const FVector Middle = (Mesh->BoundsMin + Mesh->BoundsMax) * 0.5f;
        FittedSize = Size;
        View.Frame(Middle - Size * (0.5f * Room), Middle + Size * (0.5f * Room), PictureSize, false);
    }
}

TArray<FDebugShape> MPreviewScene::MakeBones() const
{
    TArray<FDebugShape> Lines;
    const TSharedPtr<const FMeshData> Mesh = Shown.IsValid() ? Application.GetSubsystem<MAssetLoader>().FindMeshData(Shown) : nullptr;
    if (!Mesh.IsValid())
    {
        return Lines;
    }
    const TArray<FTransform> Rest = FMeshPoses::GetRestPose(*Mesh);
    const TArray<FMatrix44> Places = Pose.IsValid() && Pose->Mesh == Mesh ? Pose->Places : FMeshPoses::GetNodeMatrices(*Mesh, Rest);
    const auto IsBone = [&Mesh](int32 Node) { return Mesh->Bones.ContainsByPredicate([Node](const FMeshBone& Bone) { return Bone.Node == Node; }); };
    const auto GetPlace = [&Places](int32 Node)
    {
        const FMatrix44& Place = Places[Node];
        return FVector(Place.M[3][0], Place.M[3][1], Place.M[3][2]);
    };
    for (const FMeshBone& Bone : Mesh->Bones)
    {
        const int32 Parent = Bone.Node >= 0 ? Mesh->Nodes[Bone.Node].Parent : IndexNone;
        if (Parent != IndexNone && IsBone(Parent))
        {
            FDebugLines::AddLine(Lines, BoneColor, GetPlace(Parent), GetPlace(Bone.Node), BoneWidth * Density);
            Lines.Last().bOnTop = true;
        }
    }
    return Lines;
}

void MPreviewScene::Render(MRenderer& Renderer)
{
    const FVector2 Size = FVector2(FMath::Floor(PictureSize.X), FMath::Floor(PictureSize.Y));
    if (!bDrawn || Size.X < 1.0f || Size.Y < 1.0f || !Renderer.FitRenderTarget(Picture, Size))
    {
        return;
    }
    bDrawn = false;
    if (!WorldRenderer.IsValid())
    {
        WorldRenderer = MakeUnique<MWorldRenderer>(Application.GetSubsystem<MRenderAssets>(), Application.GetSubsystem<MAssetLoader>(), Renderer);
    }
    const FRenderViewDesc& Mode = MRenderViews::Lit;
    FRenderFrame Frame = FEditorViews::MakeFrame(*World, View, Size, Mode);
    FRenderGrid Grid;
    Grid.Color = GridColor.WithAlpha(GridAlpha);
    Grid.ColorX = Grid.Color;
    Grid.ColorY = Grid.Color;
    Grid.Scale = Density;
    Frame.Grid = Grid;
    if (bBones)
    {
        Frame.DebugShapes = MakeBones();
    }
    Renderer.SetRenderTarget(Picture.Get());
    Renderer.Clear(FRenderViews::GetBackground(Mode.Output, BackgroundColor));
    Renderer.SetCamera(FCameraView());
    WorldRenderer->DrawMeshes(*World, Frame);
    WorldRenderer->DrawDebug(Frame);
    Renderer.SetRenderTarget(nullptr);
}
