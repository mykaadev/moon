#include "Audio/MSoundPlayer.h"

#include "Assets/MAssetRegistry.h"
#include "Audio/MAudio.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogSounds = FLogCategory("Sounds");

void MSoundPlayer::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Types.RegisterSubsystem<MSoundPlayer>(Type);
}

void MSoundPlayer::Initialize(MSession& Session)
{
    // Without the audio or the assets, the player plays nothing
    Assets = Session.FindSubsystem<MAssetRegistry>();
    Audio = Assets != nullptr ? Session.FindSubsystem<MAudio>() : nullptr;
}

MSoundPlayer::~MSoundPlayer()
{
    StopAll();
}

void MSoundPlayer::OnUpdate(MWorld& World, float)
{
    if (Audio == nullptr)
    {
        return;
    }
    if (const MEntity Camera = World.FindViewCamera(); Camera.IsValid())
    {
        Audio->SetListener(FScenePlane::Of(World).ToPlane(Camera.GetComponent<FTransformComponent>().World.Location));
    }
    Playing.RemoveAll([this](FSoundHandle Handle)
    {
        return !Audio->IsPlaying(Handle);
    });
}

FSoundHandle MSoundPlayer::Play(const FSoundCue& Cue, TOptional<FVector2> Position, float VolumeScale)
{
    FSoundParams Params;
    Params.Volume = Cue.Volume * VolumeScale;
    Params.Position = Position;
    return Start(Cue, Params);
}

FSoundHandle MSoundPlayer::Start(const FSoundCue& Cue, const FSoundParams& Params)
{
    const TSharedPtr<MSound> Found = bMuted || Audio == nullptr ? nullptr : FindSound(Cue.Sound);
    if (!Found.IsValid())
    {
        return {};
    }
    const FSoundHandle Handle = Audio->Play(Found, Params);
    if (bPaused)
    {
        Audio->SetPaused(Handle, true);
    }
    Playing.Add(Handle);
    return Handle;
}

void MSoundPlayer::SetLooping(FSoundHandle& Handle, const FSoundCue& Cue, bool bOn)
{
    if (bOn && !IsPlaying(Handle))
    {
        FSoundParams Params;
        Params.Volume = Cue.Volume;
        Params.bLoop = true;
        Handle = Start(Cue, Params);
    }
    else if (!bOn && IsPlaying(Handle))
    {
        Stop(Handle);
        Handle = {};
    }
}

void MSoundPlayer::Stop(FSoundHandle Handle)
{
    if (Audio != nullptr)
    {
        Audio->Stop(Handle);
    }
}

void MSoundPlayer::OnPaused(bool bInPaused)
{
    bPaused = bInPaused;
    for (const FSoundHandle Handle : Playing)
    {
        Audio->SetPaused(Handle, bPaused);
    }
}

void MSoundPlayer::SetMuted(bool bInMuted)
{
    bMuted = bInMuted;
    if (bMuted)
    {
        StopAll();
    }
}

bool MSoundPlayer::IsPlaying(FSoundHandle Handle) const
{
    return Audio != nullptr && Audio->IsPlaying(Handle);
}

TSharedPtr<MSound> MSoundPlayer::FindSound(const TAssetRef<MSound>& Reference)
{
    if (!Reference.IsSet())
    {
        return nullptr;
    }

    // A sound that failed is tried again once its file changed
    for (const FAssetId Changed : Assets->GetChangedAssets(SeenChanges))
    {
        Failed.Remove(Changed);
    }
    SeenChanges = Assets->GetChangeCount();
    if (Failed.Contains(Reference.Id))
    {
        return nullptr;
    }

    // Audio owns the lookup; the world keeps the sound alive so short effects are not reloaded
    TResult<TSharedPtr<MSound>> Sound = Audio->LoadSound(*Assets, Reference.Id);
    if (Sound.IsError())
    {
        Loaded.Remove(Reference.Id);
        Failed.Add(Reference.Id);
        FLog::Warning(LogSounds, "{}", Sound.GetError().Message);
        return nullptr;
    }
    const TSharedPtr<MSound> Result = Sound.GetValue();
    Loaded.Add(Reference.Id, Result);
    return Result;
}

void MSoundPlayer::StopAll()
{
    for (const FSoundHandle Handle : Playing)
    {
        Audio->Stop(Handle);
    }
    Playing.SetNum(0);
}
