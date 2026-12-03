#include "Audio/MSoundPlayer.h"

#include "Assets/MAssetManager.h"
#include "Audio/MAudio.h"
#include "Components/Data/Components.h"
#include "World/Library/FTopDownPlane.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogSounds{"Sounds"};

MSoundPlayer::MSoundPlayer(MAudio& InAudio, MAssetManager& InAssets)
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
    World.Each<FCameraComponent, FTransformComponent>([this, &bFound, &BestPriority](MEntity, const FCameraComponent& Camera, const FTransformComponent& Transform)
    {
        if (Camera.bActive && (!bFound || Camera.Priority > BestPriority))
        {
            Audio.SetListener(FTopDownPlane::ToPlane(Transform.World.Location));
            bFound = true;
            BestPriority = Camera.Priority;
        }
    });
    Playing.RemoveAll([this](FSoundHandle Handle) { return !Audio.IsPlaying(Handle); });
}

FSoundHandle MSoundPlayer::Play(const TAssetRef<MSound>& Sound, const FSoundParams& Params)
{
    const TSharedPtr<MSound> Found = bMuted ? nullptr : Find(Sound);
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

void MSoundPlayer::SetLooping(FSoundHandle& Handle, const TAssetRef<MSound>& Sound, bool bOn, const FSoundParams& Params)
{
    if (bOn && !Audio.IsPlaying(Handle))
    {
        FSoundParams Loop = Params;
        Loop.bLoop = true;
        Handle = Play(Sound, Loop);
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
    TResult<TSharedPtr<MSound>> Sound = Assets.LoadSound(Reference.Id);
    if (Sound.IsError())
    {
        FLog::Warning(LogSounds, "{}", Sound.GetError().Message);
    }
    const TSharedPtr<MSound> Result = Sound.IsOk() ? Sound.GetValue() : nullptr;
    Loaded.Add(Reference.Id, Result);
    return Result;
}
