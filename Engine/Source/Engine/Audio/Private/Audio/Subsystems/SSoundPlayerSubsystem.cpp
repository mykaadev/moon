#include "Audio/Subsystems/SSoundPlayerSubsystem.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FScenePlane.h"

static constexpr FLogCategory LogSounds = FLogCategory("Sounds");

void SSoundPlayerSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Types.RegisterSubsystem<SSoundPlayerSubsystem>(Type);
}

void SSoundPlayerSubsystem::Initialize(MSession& Session)
{
    // Without the audio or the assets, the player plays nothing
    Assets = Session.FindSubsystem<MAssetRegistry>();
    Audio = Assets != nullptr ? Session.FindSubsystem<SAudioSubsystem>() : nullptr;
}

SSoundPlayerSubsystem::~SSoundPlayerSubsystem()
{
    StopAll();
}

void SSoundPlayerSubsystem::OnUpdate(MWorld& World, float)
{
    if (Audio == nullptr)
    {
        return;
    }
    if (const FEntity Camera = World.FindViewCamera(); Camera.IsValid())
    {
        Audio->SetListener(FScenePlane::Of(World).ToPlane(Camera.GetComponent<CTransformComponent>().World.Location));
    }
    Playing.RemoveAll([this](FSoundHandle Handle)
    {
        return !Audio->IsPlaying(Handle);
    });
}

FSoundHandle SSoundPlayerSubsystem::Play(const FSoundCue& Cue, TOptional<FVector2> Position, float VolumeScale)
{
    FSoundParams Params;
    Params.Volume = Cue.Volume * VolumeScale;
    Params.Position = Position;
    return Start(Cue, Params);
}

FSoundHandle SSoundPlayerSubsystem::Start(const FSoundCue& Cue, const FSoundParams& Params)
{
    const TSharedPtr<ASoundAsset> Found = bMuted || Audio == nullptr ? nullptr : FindSound(Cue.Sound);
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

void SSoundPlayerSubsystem::SetLooping(FSoundHandle& Handle, const FSoundCue& Cue, bool bOn)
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

void SSoundPlayerSubsystem::Stop(FSoundHandle Handle)
{
    if (Audio != nullptr)
    {
        Audio->Stop(Handle);
    }
}

void SSoundPlayerSubsystem::OnPaused(bool bInPaused)
{
    bPaused = bInPaused;
    for (const FSoundHandle Handle : Playing)
    {
        Audio->SetPaused(Handle, bPaused);
    }
}

void SSoundPlayerSubsystem::SetMuted(bool bInMuted)
{
    bMuted = bInMuted;
    if (bMuted)
    {
        StopAll();
    }
}

bool SSoundPlayerSubsystem::IsPlaying(FSoundHandle Handle) const
{
    return Audio != nullptr && Audio->IsPlaying(Handle);
}

TSharedPtr<ASoundAsset> SSoundPlayerSubsystem::FindSound(const TAssetRef<ASoundAsset>& Reference)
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
    TResult<TSharedPtr<ASoundAsset>> Sound = Audio->LoadSound(*Assets, Reference.Id);
    if (Sound.IsError())
    {
        Loaded.Remove(Reference.Id);
        Failed.Add(Reference.Id);
        LLogLibrary::Warning(LogSounds, "{}", Sound.GetError().Message);
        return nullptr;
    }
    const TSharedPtr<ASoundAsset> Result = Sound.GetValue();
    Loaded.Add(Reference.Id, Result);
    return Result;
}

void SSoundPlayerSubsystem::StopAll()
{
    for (const FSoundHandle Handle : Playing)
    {
        Audio->Stop(Handle);
    }
    Playing.SetNum(0);
}
