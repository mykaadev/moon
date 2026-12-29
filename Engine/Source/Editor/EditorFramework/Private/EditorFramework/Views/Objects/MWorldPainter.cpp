#include "EditorFramework/Views/Objects/MWorldPainter.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Objects/MWorldRenderer.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

MWorldPainter::MWorldPainter(MApplication& InApplication)
    : Application(InApplication)
{
}

MWorldPainter::~MWorldPainter() = default;

TUniquePtr<MWorld> MWorldPainter::MakeWorld(FAssetId Mesh, FAssetId Material)
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Entity = World->CreateEntity("Model");
    Entity.AddComponent<CTransformComponent>();
    CStaticMeshComponent& Model = Entity.AddComponent<CStaticMeshComponent>();
    Model.Mesh = Mesh;
    Model.Material = Material;
    World->RefreshTransforms();
    return World;
}

bool MWorldPainter::Draw(MRenderer& Renderer, TUniquePtr<ATextureAsset>& Picture, FVector2 Size, MWorld& World, const FRenderFrame& Frame, FColor Background)
{
    if (Size.X < 1.0f || Size.Y < 1.0f || !Renderer.FitRenderTarget(Picture, Size))
    {
        return false;
    }
    if (!WorldRenderer.IsValid())
    {
        WorldRenderer = MakeUnique<MWorldRenderer>(Application.GetSubsystem<SRenderAssetsSubsystem>(), Application.GetSubsystem<MAssetLoader>(), Renderer);
    }
    Renderer.SetRenderTarget(Picture.Get());
    Renderer.Clear(Background);
    Renderer.SetCamera(FCameraView());
    WorldRenderer->DrawMeshes(World, Frame);
    WorldRenderer->DrawDebug(Frame);
    Renderer.SetRenderTarget(nullptr);
    return true;
}
