#include "Look/MMoonMinerLook.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Rocks/MRock.h"
#include "Run/MMiningRun.h"
#include "Tweens/MTweens.h"
#include "World/FScenePlane.h"

void MMoonMinerLook::OnFixedUpdate(MWorld& World, float)
{
    if (Run == nullptr)
    {
        return;
    }
    const FScenePlane Plane = FScenePlane::Of(World);
    const FShip Ship = Run->GetShip();
    MoveCamera(Plane, Ship);
    ShowShip();
    ShapeCrystals(Plane);

    // Juice: the base pulses when ore is banked, and the ship squashes and springs back when debris hits it
    if (MTweens* const Tweens = World.FindSubsystem<MTweens>())
    {
        PlayJuice(*Tweens, Run->GetState());
    }
    MDebugDraw* const Debug = World.FindSubsystem<MDebugDraw>();
    if (Debug != nullptr && Debug->IsShown(MiningRangeCategory) && bFlying)
    {
        DrawMiningRange(*Debug, Plane, Ship);
    }
}

void MMoonMinerLook::Follow(const MMiningRun& InRun, MEntity InCamera, const FCurve& InSpeedZoom)
{
    Run = &InRun;
    Camera = InCamera;
    SpeedZoom = InSpeedZoom;
    bCameraJump = true;
}

void MMoonMinerLook::ShowScreen(bool bInFlying, float InViewSize)
{
    bCameraJump = bCameraJump || bInFlying != bFlying;
    bFlying = bInFlying;
    ViewSize = InViewSize;
    ShowShip();
}

void MMoonMinerLook::SetShipLook(MEntity InShipLook)
{
    ShipLook = InShipLook;
    ShowShip();
}

void MMoonMinerLook::JumpCamera()
{
    bCameraJump = true;
}

void MMoonMinerLook::MoveCamera(const FScenePlane& Plane, const FShip& Ship)
{
    const FVector Location = bFlying ? Plane.FromPlane(Ship.Position) : FVector::Zero();
    if (bCameraJump || Camera.GetComponent<FTransformComponent>().Local.Location != Location)
    {
        FTransformComponent& Transform = Camera.EditComponent<FTransformComponent>();
        Transform.Local.Location = Location;
        Transform.bTeleport = bCameraJump;
        bCameraJump = false;
    }
    const bool bZooms = bFlying && !SpeedZoom.Keys.IsEmpty();
    const float Size = ViewSize * (bZooms ? SpeedZoom.Evaluate(Ship.Velocity.Length()) : 1.0f);
    if (Camera.GetComponent<FCameraComponent>().ViewSize != Size)
    {
        Camera.EditComponent<FCameraComponent>().ViewSize = Size;
    }
}

void MMoonMinerLook::ShowShip()
{
    if (ShipLook.IsValid() && ShipLook.GetComponent<FSpriteComponent>().bVisible != bFlying)
    {
        ShipLook.EditComponent<FSpriteComponent>().bVisible = bFlying;
    }
}

void MMoonMinerLook::ShapeCrystals(const FScenePlane& Plane)
{
    const FQuat Upright = Plane.FromPlaneAngle(0.0f);
    for (const MEntity RockEntity : Run->GetState().Rocks)
    {
        const MRock& Rock = *RockEntity.FindBehavior<MRock>();
        const float OreFraction = static_cast<float>(Rock.Ore) / static_cast<float>(FMath::Max(1, Rock.StartOre));
        const float Scale = 0.5f + 0.5f * OreFraction;
        const FVector CrystalScale(Scale, Scale, 1.0f);
        const FQuat CrystalRotation = RockEntity.GetComponent<FTransformComponent>().Local.Rotation.Inverse() * Upright;
        const MEntity CrystalEntity = RockEntity.FindChild("Crystal");
        const FTransformComponent& Current = CrystalEntity.GetComponent<FTransformComponent>();
        if (Current.Local.Scale != CrystalScale || Current.Local.Rotation != CrystalRotation)
        {
            FTransformComponent& Crystal = CrystalEntity.EditComponent<FTransformComponent>();
            Crystal.Local.Scale = CrystalScale;
            Crystal.Local.Rotation = CrystalRotation;
        }
    }
}

void MMoonMinerLook::DrawMiningRange(MDebugDraw& Debug, const FScenePlane& Plane, const FShip& Ship) const
{
    const FVector ShipLocation = Plane.FromPlane(Ship.Position);
    Debug.Circle(MiningRangeCategory, ShipLocation, Run->GetSettings().MiningRange);
    if (const TOptional<FOreRock> Rock = Run->GetRockInRange(); Rock.IsSet())
    {
        const FVector RockLocation = Plane.FromPlane(Rock->Position);
        const FVector LabelLocation = Plane.FromPlane(Rock->Position + FVector2{0.0f, Rock->Radius + 30.0f});
        Debug.Line(MiningRangeCategory, ShipLocation, RockLocation);
        Debug.Text(MiningRangeCategory, LabelLocation, FString::Format("{} ore", Rock->Ore));
    }
}

void MMoonMinerLook::PlayJuice(MTweens& Tweens, const FMiningRunState& RunState)
{
    // A new run starts counting again
    SeenBankedOre = FMath::Min(SeenBankedOre, RunState.BankedOre);
    if (RunState.BankedOre > SeenBankedOre)
    {
        PulseBase(Tweens);
    }
    if (RunState.HitFlashTime > SeenHitFlash && ShipLook.IsValid())
    {
        SquashShip(Tweens);
    }
    SeenBankedOre = RunState.BankedOre;
    SeenHitFlash = RunState.HitFlashTime;
}

void MMoonMinerLook::PulseBase(MTweens& Tweens)
{
    const MEntity Base = Run->GetBase();
    if (!Base.IsValid() || !Base.HasComponent<FSpriteComponent>())
    {
        return;
    }
    if (!Tweens.IsActive(BasePulse))
    {
        BaseRestSize = Base.GetComponent<FSpriteComponent>().Size;
    }
    Tweens.Cancel(BasePulse);
    const FVector2 Rest = BaseRestSize;
    const auto SetSize = [Base, Rest](float Scale)
    {
        Base.EditComponent<FSpriteComponent>().Size = Rest * Scale;
    };
    BasePulse = Tweens.Create(1.0f, 1.12f, 0.12f)
                    .WithEase(EEase::OutQuad)
                    .WithLoops(2, ETweenLoop::Yoyo)
                    .WithEntity(Base)
                    .Bind(SetSize);
}

void MMoonMinerLook::SquashShip(MTweens& Tweens)
{
    const MEntity Ship = ShipLook;
    Tweens.CancelAll(Ship);
    const auto SetScale = [Ship](float Scale)
    {
        Ship.EditComponent<FTransformComponent>().Local.Scale = FVector(Scale, Scale, 1.0f);
    };
    Tweens.Create(0.7f, 1.0f, 0.45f).WithEase(EEase::OutElastic).WithEntity(Ship).Bind(SetScale);
}
