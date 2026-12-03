#include "Sounds/MMoonMinerSounds.h"

#include "Debris/MDebris.h"
#include "Game/GameTypes.h"

MMoonMinerSounds::MMoonMinerSounds(FMoonMinerSoundState& InState)
    : State(InState)
{
}

void MMoonMinerSounds::OnFixedUpdate(MWorld& World, float)
{
    if (State.Audio == nullptr || State.Content == nullptr || State.Run == nullptr)
    {
        return;
    }
    const FMiningRunState& Run = State.Run->GetState();
    const MEntity MiningRock = State.Run->GetMiningRock();
    const bool bLive = State.bEnabled && Run.End == ERunEnd::None;
    const FShip Ship = State.Run->GetShip();
    SetLoop(State.Engine, State.Content->ThrustSound, bLive && Ship.bThrusting, 0.45f);
    SetLoop(State.Laser, State.Content->LaserSound, bLive && MiningRock.IsValid(), 0.35f);

    // The ship hears: a placed sound pans to its side of the ship and fades with distance
    State.Audio->SetListener(Ship.Position);
    if (bLive && Run.CarriedOre > State.CarriedOre)
    {
        const TOptional<FVector2> Rock = MiningRock.IsValid() ? TOptional<FVector2>(FTopDownPlane::ToPlane(MiningRock.Get<FTransformComponent>().World.Location)) : TOptional<FVector2>();
        State.Audio->Play(State.Content->OreSound, {.Volume = 0.6f, .Position = Rock});
    }
    if (bLive && Run.BankedOre > State.BankedOre)
    {
        State.Audio->Play(State.Content->BankSound, {.Volume = 0.7f});
    }
    if (bLive && Run.HitFlashTime > State.HitFlashTime)
    {
        State.Audio->Play(State.Content->HitSound, {.Volume = 0.9f});
    }
    State.CarriedOre = Run.CarriedOre;
    State.BankedOre = Run.BankedOre;
    State.HitFlashTime = Run.HitFlashTime;

    // A bump is louder the faster the ship goes; debris are sensors, whose touch is a hit instead
    const MPhysics2D* const Physics = World.GetSubsystem<MPhysics2D>();
    for (const FContact2D& Contact : Physics != nullptr && bLive ? Physics->GetContacts() : TArrayView<const FContact2D>())
    {
        const MEntity Other = Contact.A == Run.Ship ? Contact.B : (Contact.B == Run.Ship ? Contact.A : MEntity());
        if (Other.IsValid() && Other.FindBehavior<MDebris>() == nullptr)
        {
            State.Audio->Play(State.Content->BumpSound, {.Volume = FMath::Clamp(Ship.Velocity.Length() / 600.0f, 0.25f, 1.0f) * 0.8f, .Position = Contact.Point});
        }
    }
}

void MMoonMinerSounds::SetLoop(FSoundHandle& Handle, const TSharedPtr<MSound>& Sound, bool bOn, float Volume) const
{
    if (bOn && !State.Audio->IsPlaying(Handle))
    {
        Handle = State.Audio->Play(Sound, {.Volume = Volume, .bLoop = true});
    }
    else if (!bOn && State.Audio->IsPlaying(Handle))
    {
        State.Audio->Stop(Handle);
    }
}
