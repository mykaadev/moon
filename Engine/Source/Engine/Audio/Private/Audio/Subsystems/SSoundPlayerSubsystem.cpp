#include "Audio/Subsystems/SSoundPlayerSubsystem.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Audio/Components/CSoundListenerComponent.h"
#include "Audio/Components/CSoundRoomComponent.h"
#include "Audio/Libraries/LAudioSpaceLibrary.h"
#include "Audio/Space/Objects/MSoundSpace.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Audio/Types/FAudioSettings.h"
#include "Audio/Types/FSoundSettings.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FScenePlane.h"

static constexpr FLogCategory LogSounds = FLogCategory("Sounds");

struct SSoundPlayerSubsystem::FPlayed final
{
    /** The sound */
    FSoundHandle Handle;

    /** The entity whose place it has, if any */
    FEntity Follows;

    /** Its place and its way to the ears */
    TOptional<MSoundSpace::FSound> Space;

    /** False for one that walls do nothing to */
    bool bWallsCount = true;
};

void SSoundPlayerSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Types.RegisterSubsystem<SSoundPlayerSubsystem>(Type);
}

void SSoundPlayerSubsystem::RegisterCategory(MDebugCategoryRegistry& Categories)
{
    FDebugCategory Sounds(FName::FromRuntime(Category), "Sounds", "World", FColor(120, 210, 255));
    Sounds.Legend.Emplace(FColor(120, 210, 255), "How far it carries");
    Sounds.Legend.Emplace(FColor(120, 230, 130), "Its way to the listener");
    Sounds.Legend.Emplace(FColor(255, 110, 90), "Muffled by a wall");
    Sounds.Legend.Emplace(FColor(255, 200, 90), "What a wall throws back");
    Categories.Register(MoveTemp(Sounds));
}

SSoundPlayerSubsystem::SSoundPlayerSubsystem()
    : Space(MakeUnique<MSoundSpace>())
{
}

void SSoundPlayerSubsystem::Initialize(MSession& Session)
{
    // Without the audio or the assets, the player plays nothing
    Assets = Session.FindSubsystem<MAssetRegistry>();
    Audio = Assets != nullptr ? Session.FindSubsystem<SAudioSubsystem>() : nullptr;
    Values = Session.FindSubsystem<MSettingRegistry>();
}

SSoundPlayerSubsystem::~SSoundPlayerSubsystem()
{
    StopAll();
    if (Audio != nullptr && !ChangedBuses.IsEmpty())
    {
        Audio->SetRoom(FSoundRoom());
    }
    for (const FString& Bus : ChangedBuses)
    {
        Audio->SetBusEffects(Bus, {});
    }
}

FEntity SSoundPlayerSubsystem::FindListener(MWorld& World, FSoundListener& Out) const
{
    Out.Plane = FScenePlane::Of(World);
    const FEntity Camera = World.FindViewCamera();
    FEntity Hears = Camera;
    FVector Offset;
    bool bFacesLikeCamera = false;
    World.Each<CSoundListenerComponent, CTransformComponent>([&](FEntity Entity, const CSoundListenerComponent& Listener, const CTransformComponent&)
    {
        if (Entity.IsActive() && (Hears == Camera || !Hears.IsValid()))
        {
            Hears = Entity;
            Offset = Listener.Offset;
            bFacesLikeCamera = Listener.bFacesLikeCamera && Camera.IsValid();
        }
    });
    if (Hears.IsValid())
    {
        const FTransform& Place = Hears.GetComponent<CTransformComponent>().World;
        Out.Place = Place.TransformPosition(Offset);
        Out.Rotation = bFacesLikeCamera ? Camera.GetComponent<CTransformComponent>().World.Rotation : Place.Rotation;
    }
    return Hears;
}

void SSoundPlayerSubsystem::UpdateEmitters(MWorld& World)
{
    (void)Emitters.Follow(World, [this](const FEmitter& Gone) { Stop(Gone.Handle); }, [this](FEmitter& Emitter)
    {
        const CSoundComponent& Sound = Emitter.Entity.GetComponent<CSoundComponent>();
        if (Emitter.bStarted && Sound == Emitter.Last)
        {
            return;
        }

        // How loud, how high and how far change while it plays. Anything else starts it anew
        CSoundComponent Same = Emitter.Last;
        Same.Sound.Volume = Sound.Sound.Volume;
        Same.Sound.Pitch = Sound.Sound.Pitch;
        Same.Sound.Reach = Sound.Sound.Reach;
        FPlayed* const Played = Emitter.bStarted && Same == Sound ? Find(Emitter.Handle) : nullptr;
        const bool bGoesOn = Emitter.bStarted && Same == Sound;
        Emitter.Last = Sound;
        Emitter.bStarted = true;
        if (bGoesOn)
        {
            if (Played != nullptr)
            {
                Audio->SetVolume(Emitter.Handle, Sound.Sound.Volume);
                Audio->SetPitch(Emitter.Handle, Sound.Sound.Pitch);
                if (Played->Space.IsSet())
                {
                    Played->Space->Reach = Sound.Sound.Reach;
                }
            }
            return;
        }
        Stop(Emitter.Handle);
        Emitter.Handle = {};
        if (Sound.bPlays && Sound.Sound.Sound.IsSet())
        {
            const FVector Place = Emitter.Entity.GetComponent<CTransformComponent>().World.Location;
            Emitter.Handle = Start(Sound.Sound, Sound.Sound.Volume, Sound.bLoops, Sound.bEverywhere ? TOptional<FVector>() : TOptional<FVector>(Place),
                Emitter.Entity, Sound.bWallsCount);
        }
    });
}

void SSoundPlayerSubsystem::OnUpdate(MWorld& World, float DeltaTime)
{
    if (Audio == nullptr)
    {
        return;
    }
    ENGINE_TRACE_SCOPE("Sounds.Update");
    UpdateEmitters(World);
    Playing.RemoveAll([this](const TUniquePtr<FPlayed>& Played) { return !Audio->IsPlaying(Played->Handle); });
    FSoundListener Listener;
    const FEntity Hearer = FindListener(World, Listener);
    if (!Hearer.IsValid() || bMuted)
    {
        return;
    }
    const FSoundSettings Settings = LSceneLibrary::GetSettings<FSoundSettings>(World);
    Listener.Doppler = Settings.Doppler;
    Audio->SetListener(Listener);

    // A sound goes with its entity, and stays where that was when it goes
    TArray<MSoundSpace::FSound*> Near;
    for (const TUniquePtr<FPlayed>& Played : Playing)
    {
        if (!Played->Space.IsSet())
        {
            continue;
        }
        MSoundSpace::FSound& Sound = *Played->Space;
        if (Played->Follows.IsValid())
        {
            Sound.Place = Played->Follows.GetComponent<CTransformComponent>().World.Location;
        }
        if (Played->bWallsCount && LAudioSpaceLibrary::GetDistance(Listener, Sound.Place) < Sound.Reach.Far)
        {
            Near.Add(&Sound);
        }
        else
        {
            Sound.bKnown = false;
        }
    }
    const int32 Rays = Values != nullptr ? Values->GetSettings<FAudioSettings>().Rays : FAudioSettings().Rays;
    Space->Update(World, Listener, Hearer, Settings, Rays, Near, DeltaTime);
    for (const TUniquePtr<FPlayed>& Played : Playing)
    {
        if (Played->Space.IsSet())
        {
            Audio->SetPlace(Played->Handle, Played->Space->Place, Played->Space->Reach);
            Audio->SetPath(Played->Handle, Played->Space->Path);
        }
    }
    UpdateRoom(World, Listener, Settings);
}

void SSoundPlayerSubsystem::UpdateRoom(MWorld& World, const FSoundListener& Listener, const FSoundSettings& Settings)
{
    // The box that the listener is deepest in says how it rings
    Room = Space->GetRoom();
    const CSoundRoomComponent* Box = nullptr;
    float Share = 0.0f;
    World.Each<CSoundRoomComponent, CTransformComponent>([&](FEntity Entity, const CSoundRoomComponent& Each, const CTransformComponent& Place)
    {
        if (!Entity.IsActive())
        {
            return;
        }
        const FVector Ears = Listener.Plane.bFlat
            ? Listener.Plane.FromPlane(Listener.Plane.ToPlane(Listener.Place), Listener.Plane.GetDepth(Place.World.Location))
            : Listener.Place;
        const FVector Outside = FVector::Max(Place.World.InverseTransformPosition(Ears).GetAbs() - Each.Size * 0.5f, FVector::Zero());
        const float Inside = 1.0f - Outside.Length() / LMathLibrary::Max(Each.Fade, 1.0f);
        if (Inside > Share)
        {
            Share = Inside;
            Box = &Each;
        }
    });
    TArray<FSoundBusSettings> Buses = Settings.Buses;
    if (Box != nullptr)
    {
        Room.Decay = LMathLibrary::Lerp(Room.Decay, Box->Decay, Share);
        Room.Amount = LMathLibrary::Lerp(Room.Amount, Box->Amount, Share);
        Room.Brightness = LMathLibrary::Lerp(Room.Brightness, Box->Brightness, Share);
        for (FSoundEcho& Echo : Room.Echoes)
        {
            Echo.Strength *= 1.0f - Share;
        }
        if (Share >= 1.0f && !Box->Effects.IsEmpty())
        {
            FSoundBusSettings* Effects = Buses.FindByPredicate([](const FSoundBusSettings& Bus) { return Bus.Bus == "Effects"; });
            Effects = Effects != nullptr ? Effects : &Buses.Emplace();
            Effects->Effects.Append(Box->Effects);
        }
    }
    Audio->SetRoom(Room);
    for (const FString& Bus : ChangedBuses)
    {
        if (!Buses.ContainsByPredicate([&Bus](const FSoundBusSettings& Each) { return Each.Bus == Bus; }))
        {
            Audio->SetBusEffects(Bus, {});
        }
    }
    ChangedBuses.Clear();
    for (const FSoundBusSettings& Bus : Buses)
    {
        Audio->SetBusEffects(Bus.Bus, Bus.Effects);
        ChangedBuses.Add(Bus.Bus);
    }
}

void SSoundPlayerSubsystem::OnOriginShifted(MWorld&, const FVector& Offset)
{
    for (const TUniquePtr<FPlayed>& Played : Playing)
    {
        if (Played->Space.IsSet())
        {
            Played->Space->Place = Played->Space->Place - Offset;
            Played->Space->Corner.Reset();
        }
    }
    Space->Reset();
}

FSoundHandle SSoundPlayerSubsystem::Play(const FSoundCue& Cue, TOptional<FVector> Place, float VolumeScale)
{
    return Start(Cue, Cue.Volume * VolumeScale, false, Place, FEntity(), true);
}

FSoundHandle SSoundPlayerSubsystem::PlayAt(const FSoundCue& Cue, FEntity Entity, float VolumeScale)
{
    const CTransformComponent* const Place = Entity.IsValid() ? Entity.FindComponent<CTransformComponent>() : nullptr;
    return Start(Cue, Cue.Volume * VolumeScale, false, Place != nullptr ? TOptional<FVector>(Place->World.Location) : TOptional<FVector>(),
        Place != nullptr ? Entity : FEntity(), true);
}

FSoundHandle SSoundPlayerSubsystem::Start(
    const FSoundCue& Cue, float Volume, bool bLoop, TOptional<FVector> Place, FEntity Follows, bool bWallsCount)
{
    const TSharedPtr<ASoundAsset> Found = bMuted || Audio == nullptr ? nullptr : FindSound(Cue.Sound);
    if (!Found.IsValid())
    {
        return {};
    }
    FSoundParams Params;
    Params.Volume = Volume;
    Params.Pitch = Cue.Pitch * (Cue.Variety > 0.0f ? Random.FloatInRange(1.0f - Cue.Variety, 1.0f + Cue.Variety) : 1.0f);
    Params.bLoop = bLoop;
    Params.Bus = Cue.Bus;
    Params.Place = Place;
    Params.Reach = Cue.Reach;
    const FSoundHandle Handle = Audio->Play(Found, Params);
    if (bPaused)
    {
        Audio->SetPaused(Handle, true);
    }
    FPlayed& Played = *Playing.Emplace(MakeUnique<FPlayed>());
    Played.Handle = Handle;
    Played.bWallsCount = bWallsCount;
    if (Place.IsSet())
    {
        Played.Follows = Follows;
        MSoundSpace::FSound& Sound = Played.Space.Emplace();
        Sound.Place = Place.GetValue();
        Sound.Entity = Follows;
        Sound.Reach = Cue.Reach;
    }
    return Handle;
}

void SSoundPlayerSubsystem::SetLooping(FSoundHandle& Handle, const FSoundCue& Cue, bool bOn)
{
    if (bOn && !IsPlaying(Handle))
    {
        Handle = Start(Cue, Cue.Volume, true, {}, FEntity(), true);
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
    for (const TUniquePtr<FPlayed>& Played : Playing)
    {
        Audio->SetPaused(Played->Handle, bPaused);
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

SSoundPlayerSubsystem::FPlayed* SSoundPlayerSubsystem::Find(FSoundHandle Handle) const
{
    const TUniquePtr<FPlayed>* const Found = Playing.FindByPredicate([Handle](const TUniquePtr<FPlayed>& Played) { return Played->Handle.Id == Handle.Id; });
    return Found != nullptr && Handle.IsValid() ? Found->Get() : nullptr;
}

const FSoundPath* SSoundPlayerSubsystem::FindPath(FSoundHandle Handle) const
{
    const FPlayed* const Played = Find(Handle);
    return Played != nullptr && Played->Space.IsSet() ? &Played->Space->Path : nullptr;
}

void SSoundPlayerSubsystem::AddDebugShapes(MWorld& World, const SDebugDrawSubsystem& Debug, float, TArray<FDebugShape>& Out) const
{
    const FDebugCategory* const Found = Debug.FindCategory(Category);
    if (!Debug.IsShown(Category) || Found == nullptr)
    {
        return;
    }
    const FScenePlane Plane = FScenePlane::Of(World);
    const FColor Reaches = Found->Legend[0].Color;
    const auto AddLine = [&](FColor Color, const FVector& From, const FVector& To)
    {
        FDebugShape& Line = Out.Emplace();
        Line.Type = Plane.bFlat ? EDebugShape::Line : EDebugShape::Line3D;
        Line.From = From;
        Line.To = To;
        Line.Color = Color;
        Line.bOnTop = true;
    };
    const auto AddReach = [&](const FVector& Place, const FSoundReach& Reach)
    {
        for (const float Radius : {Reach.Near, Reach.Far})
        {
            const FColor Color = Radius == Reach.Near ? Reaches : FColor(Reaches.R / 2, Reaches.G / 2, Reaches.B / 2);
            if (Plane.bFlat)
            {
                FDebugShape& Circle = Out.Emplace();
                Circle.Type = EDebugShape::Circle;
                Circle.From = Place;
                Circle.Radius = Radius;
                Circle.Color = Color;
            }
            else
            {
                LDebugLinesLibrary::AddSphere(Out, Color, Place, FQuat::Identity(), Radius);
            }
        }
    };
    World.Each<CSoundComponent, CTransformComponent>([&](FEntity Entity, const CSoundComponent& Sound, const CTransformComponent& Place)
    {
        if (Entity.IsActive() && !Sound.bEverywhere)
        {
            AddReach(Place.World.Location, Sound.Sound.Reach);
        }
    });
    World.Each<CSoundRoomComponent, CTransformComponent>([&](FEntity Entity, const CSoundRoomComponent& Box, const CTransformComponent& Place)
    {
        if (!Entity.IsActive())
        {
            return;
        }
        if (!Plane.bFlat)
        {
            LDebugLinesLibrary::AddBox(Out, Reaches, Place.World.Location, Box.Size * Place.World.Scale, Place.World.Rotation);
            return;
        }
        FDebugShape& Shape = Out.Emplace();
        Shape.Type = EDebugShape::Box;
        Shape.From = Place.World.Location;
        Shape.Size = Plane.ToPlane(Box.Size * Place.World.Scale);
        Shape.Rotation = Place.World.Rotation;
        Shape.Color = Reaches;
    });
    if (Audio == nullptr || Playing.IsEmpty())
    {
        return;
    }

    // From here on it is about what plays now: the way of each sound, and what the listener has around it
    const FVector Ears = Audio->GetListener().Place;
    static constexpr float WallMark = 20.0f;
    for (const MSoundSpace::FWay& Way : Space->GetWays())
    {
        if (Way.bHits)
        {
            AddLine(FColor(150, 150, 160), Way.Point, Way.Point + Way.Normal * WallMark);
        }
    }
    for (const TUniquePtr<FPlayed>& Played : Playing)
    {
        if (!Played->Space.IsSet())
        {
            continue;
        }
        const MSoundSpace::FSound& Sound = *Played->Space;
        if (LAudioSpaceLibrary::GetDistance(Audio->GetListener(), Sound.Place) > Sound.Reach.Far)
        {
            continue;
        }
        if (!Played->Follows.IsValid() || !Played->Follows.HasComponent<CSoundComponent>())
        {
            AddReach(Sound.Place, Sound.Reach);
        }
        const FSoundPath& Path = Sound.Path;
        const FColor Color = FColor::Lerp(Found->Legend[2].Color, Found->Legend[1].Color, Path.Open);
        const FVector Bend = Path.From.Get(Sound.Place);
        AddLine(Color, Ears, Bend);
        AddLine(Color, Bend, Sound.Place);
        for (const FSoundBounce& Bounce : Path.Bounces)
        {
            // The wall is halfway between the sound and its mirror image
            const FVector Wall = (Bounce.From + Sound.Place) * 0.5f;
            const FVector Normal = (Sound.Place - Bounce.From).GetSafeNormal();
            const FVector Way = Bounce.From - Ears;
            const float Along = FVector::DotProduct(Way, Normal);
            const FVector Meets = LMathLibrary::Abs(Along) > 1.0f ? Ears + Way * (FVector::DotProduct(Wall - Ears, Normal) / Along) : Wall;
            AddLine(Found->Legend[3].Color, Ears, Meets);
            AddLine(Found->Legend[3].Color, Meets, Sound.Place);
        }
    }
}

TSharedPtr<ASoundAsset> SSoundPlayerSubsystem::FindSound(const TAssetRef<ASoundAsset>& Reference)
{
    if (!Reference.IsSet())
    {
        return nullptr;
    }

    // One that failed is tried again once its file changed. A long one may turn out to be damaged only while it plays
    const TSharedPtr<ASoundAsset>* const Known = Loaded.Find(*Assets, Reference.Id);
    if (Known != nullptr && (!Known->IsValid() || (*Known)->GetProblem().IsEmpty()))
    {
        return *Known;
    }
    TResult<TSharedPtr<ASoundAsset>> Sound = Audio->LoadSound(*Assets, Reference.Id);
    if (Sound.IsError())
    {
        Loaded.Add(Reference.Id, nullptr);
        LLogLibrary::Warning(LogSounds, "{}", Sound.GetError().Message);
        return nullptr;
    }
    return Loaded.Add(Reference.Id, Sound.GetValue());
}

void SSoundPlayerSubsystem::StopAll()
{
    for (const TUniquePtr<FPlayed>& Played : Playing)
    {
        Audio->Stop(Played->Handle);
    }
    Playing.Clear();
}
