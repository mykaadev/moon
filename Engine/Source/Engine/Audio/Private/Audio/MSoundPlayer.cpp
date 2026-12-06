#include "Audio/MSoundPlayer.h"

#include "Assets/MAssetRegistry.h"
#include "Audio/MAudio.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogSounds{"Sounds"};

void MSoundPlayer::RegisterSubsystem(MComponentRegistry& Types, MAudio& InAudio, const MAssetRegistry& InAssets)
{
    Types.RegisterSubsystem<MSoundPlayer>({
        .Group = ETickGroup::Late,
        .Create = [Audio = &InAudio, Assets = &InAssets]()
        {
            return TUniquePtr<MSubsystem>(MakeUnique<MSoundPlayer>(*Audio, *Assets));
        },
    });
}

MSoundPlayer::MSoundPlayer(MAudio& InAudio, const MAssetRegistry& InAssets)
    : Audio(InAudio)
    , Assets(InAssets)
{
}

MSoundPlayer::~MSoundPlayer()
{
    for (const FSoundHandle Handle : Playing)
    {
        Audio.Stop(Handle);
    }
}

void MSoundPlayer::OnUpdate(MWorld& World, float)
{
    // The active camera with the highest priority hears
    bool bFound = false;
    int32 BestPriority = 0;
    const FScenePlane Plane = FScenePlane::Of(World);
    World.Each<FCameraComponent, FTransformComponent>([this, &bFound, &BestPriority, Plane](MEntity, const FCameraComponent& Camera, const FTransformComponent& Transform)
    {
        if (Camera.bActive && (!bFound || Camera.Priority > BestPriority))
        {
            Audio.SetListener(Plane.ToPlane(Transform.World.Location));
            bFound = true;
            BestPriority = Camera.Priority;
        }
    });
    Playing.RemoveAll([this](FSoundHandle Handle) { return !Audio.IsPlaying(Handle); });
}

FSoundHandle MSoundPlayer::Play(const FSoundCue& Cue, TOptional<FVector2> Position, float VolumeScale)
{
    return Start(Cue, {.Volume = Cue.Volume * VolumeScale, .Position = Position});
}

FSoundHandle MSoundPlayer::Start(const FSoundCue& Cue, const FSoundParams& Params)
{
    const TSharedPtr<MSound> Found = bMuted ? nullptr : Find(Cue.Sound);
    if (!Found.IsValid())
    {
        return {};
    }
    const FSoundHandle Handle = Audio.Play(Found, Params);
    if (bPaused)
    {
        Audio.SetPaused(Handle, true);
    }
    Playing.Add(Handle);
    return Handle;
}

void MSoundPlayer::SetLooping(FSoundHandle& Handle, const FSoundCue& Cue, bool bOn)
{
    if (bOn && !Audio.IsPlaying(Handle))
    {
        Handle = Start(Cue, {.Volume = Cue.Volume, .bLoop = true});
    }
    else if (!bOn && Audio.IsPlaying(Handle))
    {
        Stop(Handle);
        Handle = {};
    }
}

void MSoundPlayer::Stop(FSoundHandle Handle)
{
    Audio.Stop(Handle);
}

void MSoundPlayer::SetPaused(bool bInPaused)
{
    bPaused = bInPaused;
    for (const FSoundHandle Handle : Playing)
    {
        Audio.SetPaused(Handle, bPaused);
    }
}

void MSoundPlayer::SetMuted(bool bInMuted)
{
    bMuted = bInMuted;
    if (bMuted)
    {
        for (const FSoundHandle Handle : Playing)
        {
            Audio.Stop(Handle);
        }
        Playing.SetNum(0);
    }
}

bool MSoundPlayer::IsPlaying(FSoundHandle Handle) const
{
    return Audio.IsPlaying(Handle);
}

TSharedPtr<MSound> MSoundPlayer::Find(const TAssetRef<MSound>& Reference)
{
    if (!Reference.IsSet())
    {
        return nullptr;
    }
    if (const TSharedPtr<MSound>* const Found = Loaded.Find(Reference.Id))
    {
        return *Found;
    }
    TResult<TSharedPtr<MSound>> Sound = Audio.LoadSound(Assets, Reference.Id);
    if (Sound.IsError())
    {
        FLog::Warning(LogSounds, "{}", Sound.GetError().Message);
    }
    const TSharedPtr<MSound> Result = Sound.IsOk() ? Sound.GetValue() : nullptr;
    Loaded.Add(Reference.Id, Result);
    return Result;
}
