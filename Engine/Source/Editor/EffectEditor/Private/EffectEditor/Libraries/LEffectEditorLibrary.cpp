#include "EffectEditor/Libraries/LEffectEditorLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/EditorRegistries/Types/FPlacedEntity.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "Particles/Types/ParticleModules.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Objects/MWorld.h"

// The type of the files, as the module Particles registers it
static constexpr FName EffectType = FName("Effect");

// The speeds of the buttons
static constexpr float Speeds[] = {0.1f, 1.0f, 2.0f};

// How long an effect that plays once stays over before the preview plays it again, in seconds
static constexpr float Pause = 0.6f;

// How long the view looks ahead to fit the effect, and the steps of a jump, in seconds
static constexpr float LooksAhead = 2.0f;
static constexpr float JumpStep = 0.05f;

// The circle in which the preview moves an effect, in centimeters, and how long one round takes, in seconds
static constexpr float CircleRadius = 100.0f;
static constexpr float CircleSeconds = 1.6f;

void LEffectEditorLibrary::Read(FEffectEditorData& Data, IEditorContext& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Asset);
    Data.bReadOnly = Entry != nullptr && MAssetRegistry::CheckCanChange(*Entry).IsError();
    const TResult<FString> Text = Registry.LoadText(Data.Asset, EffectType);
    FEffect Effect;
    const TResult<void> Read = Text.IsOk() ? LDataFilesLibrary::Read(LReflectionLibrary::GetStruct<FEffect>(), &Effect, *Text, "The file") : TResult<void>(Text.GetError());
    Data.Problem = Read.IsOk() ? FString() : Read.GetError().Message;
    Data.Effect = MoveTemp(Effect);
    Data.bChanged = false;
    Data.bStale = true;
}

TResult<FString> LEffectEditorLibrary::Save(FEffectEditorData& Data, IEditorContext& Editor)
{
    MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Saved = LFileEditsLibrary::ChangeAsset(Editor.GetTransactions(), Registry, "", Data.Asset, EffectType, [&Data](const FString& Before) -> TResult<FString>
    {
        return LDataFilesLibrary::Write(LReflectionLibrary::GetStruct<FEffect>(), &Data.Effect, Before);
    });

    // What the file says counts, also after a change that failed
    Read(Data, Editor);
    return Saved;
}

TResult<FString> LEffectEditorLibrary::MakeCopy(const FEffectEditorData& Data, IEditorContext& Editor)
{
    const TOptional<FCommandResult> Made = Editor.RunCommand("asset.duplicate", FCommandArguments().SetArgument("asset", Data.Asset.ToString()).SetArgument("folder", "Content"));
    if (!Made.IsSet())
    {
        return FString();
    }
    (void)Editor.RunCommand("asset.open", FCommandArguments().SetArgument("asset", FAssetId(Made->Asset).ToString()));
    return Made->Message;
}

void LEffectEditorLibrary::MarkChanged(FEffectEditorData& Data)
{
    Data.bChanged = true;
    Data.bStale = true;
}

FParticleEmitter* LEffectEditorLibrary::FindEmitter(FEffectEditorData& Data)
{
    return Data.Effect.Emitters.IsValidIndex(Data.Emitter) ? &Data.Effect.Emitters[Data.Emitter] : nullptr;
}

float LEffectEditorLibrary::GetLength(const FEffect& Effect)
{
    float Length = 0.5f;
    for (const FParticleEmitter& Emitter : Effect.Emitters)
    {
        Length = LMathLibrary::Max(Length, Emitter.WaitsForOthers() ? 0.0f : Emitter.Delay + Emitter.Duration);
    }
    return Length;
}

bool LEffectEditorLibrary::NeedsFloor(const FEffect& Effect)
{
    return Effect.Emitters.ContainsByPredicate([](const FParticleEmitter& Emitter)
    {
        return Emitter.Modules.ContainsByPredicate([](const TAnyOf<FParticleModule>& Module) { return Module.IsSet() && Module.Get()->GetGroup() == EParticleGroup::Hits; });
    });
}

float LEffectEditorLibrary::FindFloor(const FEffect& Effect)
{
    static constexpr float Nearest = 100.0f;
    static constexpr float ForWidth = 0.4f;
    float Below = Nearest;
    for (const FParticleEmitter& Emitter : Effect.Emitters)
    {
        for (const TAnyOf<FParticleModule>& Module : Emitter.Modules)
        {
            if (const FParticleBoxModule* const Box = Module.Find<FParticleBoxModule>())
            {
                Below = LMathLibrary::Max(Below, LMathLibrary::Max(Box->Size.X, Box->Size.Y) * ForWidth);
            }
        }
    }
    return -Below;
}

bool LEffectEditorLibrary::NeedsMove(const FEffect& Effect)
{
    return Effect.Emitters.ContainsByPredicate([](const FParticleEmitter& Emitter)
    {
        const bool bBand = Emitter.Look.IsSet() && Emitter.Look.Get()->GetBand().IsSet();
        return (bBand && !Emitter.WaitsForOthers()) || Emitter.Modules.ContainsByPredicate([](const TAnyOf<FParticleModule>& Module) { return Module.Find<FParticleDistanceModule>() != nullptr; });
    });
}

FTransform LEffectEditorLibrary::GetPlace(const FEffectEditorData& Data)
{
    FTransform Place;
    if (Data.bMoves)
    {
        const float Angle = LMathLibrary::Wrap(Data.Time / CircleSeconds, 1.0f) * 2.0f * LMathLibrary::Pi;
        const FVector Side = Data.bFlat ? FVector::Up() : FVector::Right();
        Place.Location = (FVector::Forward() * LMathLibrary::Cos(Angle) + Side * LMathLibrary::Sin(Angle)) * CircleRadius;
        Place.Rotation = FQuat::FromAxisAngle(FVector::CrossProduct(FVector::Forward(), Side), Angle + LMathLibrary::Pi * 0.5f);
    }
    return Place;
}

void LEffectEditorLibrary::Advance(FEffectEditorData& Data, float Seconds)
{
    Data.Time += Seconds;
    Data.Effects->Move(Data.Play, GetPlace(Data));
    Data.Scene->GetWorld().Update(Seconds, 1.0f);
}

void LEffectEditorLibrary::PutFloor(FEffectEditorData& Data)
{
    const bool bFloor = NeedsFloor(Data.Effect);
    Data.Effects->SetFloor(bFloor ? TOptional<float>(Data.Floor) : TOptional<float>());
    Data.Scene->SetGroundHeight(bFloor ? Data.Floor : 0.0f);
}

void LEffectEditorLibrary::MakeScene(FEffectEditorData& Data, IEditorContext& Editor)
{
    if (!Data.Scene.IsValid())
    {
        Data.Scene = MakeUnique<MPreviewScene>(Editor.GetApplication());
        MWorld& World = Data.Scene->GetWorld();
        const FEntity Camera = World.CreateEntity("Camera");
        Camera.AddComponent<CTransformComponent>();
        CCameraComponent& Lens = Camera.AddComponent<CCameraComponent>();
        Lens.Exposure.bAutomatic = true;
        World.CreateEntity("Settings").AddComponent<CSceneSettingsComponent>().Plane = EScenePlane::Side;
        Data.Effects = &World.AddSubsystem<SEffectsSubsystem>(ETickGroup::Late);
        Data.Effects->KeepMoving(true);
    }

    // Effects are flat where the camera is, so this camera only says which way it is
    const FEntity Camera = Data.Scene->GetWorld().FindViewCamera();
    Camera.EditComponent<CCameraComponent>().Projection = Data.bFlat ? ECameraProjection::Orthographic : ECameraProjection::Perspective;
}

void LEffectEditorLibrary::Restart(FEffectEditorData& Data)
{
    Data.Time = 0.0f;
    Data.Over = 0.0f;
    if (Data.Effects != nullptr)
    {
        PutFloor(Data);
        Data.Effects->Remove(Data.Play);
        Data.Play = Data.Effects->Play(MakeShared<FEffect>(Data.Effect), GetPlace(Data));
        Data.bStale = false;
    }
}

void LEffectEditorLibrary::GoTo(FEffectEditorData& Data, float Seconds)
{
    Restart(Data);
    Data.bPlaying = false;
    while (Data.Effects != nullptr && Data.Time + JumpStep <= Seconds)
    {
        Advance(Data, JumpStep);
    }
    Data.Time = Seconds;
}

void LEffectEditorLibrary::Fit(FEffectEditorData& Data)
{
    FVector Min = FVector(-20.0f, -20.0f, -20.0f);
    FVector Max = FVector(20.0f, 20.0f, 20.0f);
    if (!Data.bPrepared)
    {
        Data.Floor = FindFloor(Data.Effect);
        Data.bMoves = NeedsMove(Data.Effect);
        Data.bPrepared = true;
    }
    Restart(Data);
    while (Data.Time < LooksAhead)
    {
        Advance(Data, JumpStep);
        Data.Effects->AddBounds(Data.Play, Min, Max);
    }
    Data.Scene->ShowBox(Min, Max);
    Data.bFits = false;
    Restart(Data);
}

void LEffectEditorLibrary::Update(FEffectEditorData& Data, IEditorContext& Editor)
{
    const double Clock = Editor.GetApplication().GetRunSeconds();
    const float Passed = LMathLibrary::Clamp(static_cast<float>(Clock - Data.ClockBefore), 0.0f, 0.1f);
    Data.ClockBefore = Clock;
    if (!Data.Problem.IsEmpty())
    {
        return;
    }
    Data.Emitter = LMathLibrary::Clamp(Data.Emitter, Data.Effect.Emitters.IsEmpty() ? IndexNone : 0, Data.Effect.Emitters.Num() - 1);
    MakeScene(Data, Editor);
    if (Data.bFits)
    {
        Fit(Data);
    }

    // A change goes on where the effect is, so that a person sees it at once
    PutFloor(Data);
    if (Data.bStale)
    {
        Data.Effects->Change(Data.Play, MakeShared<FEffect>(Data.Effect));
        Data.bStale = false;
    }
    const float Step = Data.bPlaying ? Passed * Speeds[Data.Speed] : 0.0f;
    if (!Data.Effects->IsPlaying(Data.Play))
    {
        Data.Over += Step;
        if (Data.Over >= Pause)
        {
            Restart(Data);
        }
    }
    const uint64 Before = LSystemLibrary::GetMonotonicNanoseconds();
    Advance(Data, Step);
    const float Cost = static_cast<float>(LSystemLibrary::GetSecondsSince(Before) * 1000.0);
    Data.Cost = LMathLibrary::Lerp(Data.Cost, Cost, 0.05f);
}

void LEffectEditorLibrary::RenameSource(FEffect& Effect, FStringView Before, FStringView After)
{
    if (Before == After || Effect.Emitters.ContainsByPredicate([Before](const FParticleEmitter& Emitter) { return Emitter.Name == Before; }))
    {
        return;
    }
    for (FParticleEmitter& Emitter : Effect.Emitters)
    {
        for (TAnyOf<FParticleModule>& Module : Emitter.Modules)
        {
            if (FParticleAfterModule* const Waits = Module.Find<FParticleAfterModule>(); Waits != nullptr && Waits->Emitter == Before)
            {
                Waits->Emitter = FString(After);
            }
        }
    }
}

FString LEffectEditorLibrary::FindProblem(const FEffect& Effect, int32 Index, int32 Count)
{
    const FParticleEmitter& Emitter = Effect.Emitters[Index];
    for (const TAnyOf<FParticleModule>& Each : Emitter.Modules)
    {
        const FParticleModule* const Module = Each.Get();
        if (Module == nullptr || !Module->bOn || Module->GetGroup() != EParticleGroup::Appear)
        {
            continue;
        }
        if (Each.GetStruct() == &LReflectionLibrary::GetStruct<FParticleAfterModule>() && Module->GetSource().Emitter.IsEmpty())
        {
            return "After Another needs an emitter to wait for.";
        }
        const FParticleSource Source = Module->GetSource();
        const FParticleEmitter* const From = Effect.Emitters.FindByPredicate([&Source](const FParticleEmitter& Other) { return Other.Name == Source.Emitter; });
        if (!Source.Emitter.IsEmpty() && From == nullptr)
        {
            return FString::Format("It waits for the emitter {}, which this effect does not have.", Source.Emitter);
        }
        if (From != nullptr && Source.When == EParticleEvent::Hits
            && !From->Modules.ContainsByPredicate([](const TAnyOf<FParticleModule>& Other) { return Other.IsSet() && Other.Get()->bOn && Other.Get()->GetGroup() == EParticleGroup::Hits; }))
        {
            return FString::Format("It waits until {} hits something, but that emitter goes through everything. Add Collide to it.", Source.Emitter);
        }
    }
    return Count >= Emitter.Most ? FString("It has as many particles as Most at Once allows, so no more appear.") : FString();
}

TArray<FMenuItem> LEffectEditorLibrary::BuildAddMenu(IEditorContext& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::Action("Dots", EEffectAction::AddEmitter, false, true, "", "A small fountain of dots, to start from"));
    MApplication& Application = Editor.GetApplication();
    SDataLibrarySubsystem& Files = Application.GetSubsystem<SDataLibrarySubsystem>();
    for (const FAssetEntry& Entry : Application.GetSubsystem<MAssetRegistry>().GetEntries(EffectType))
    {
        const FEffect* const Effect = Files.Find<FEffect>(Entry.Id);
        if (Effect == nullptr || Effect->Emitters.IsEmpty())
        {
            continue;
        }
        Items.Add(LMenusLibrary::Section(FString::Format("From {}", MAssetRegistry::GetDisplayName(Entry))));
        for (int32 Index = 0; Index < Effect->Emitters.Num(); ++Index)
        {
            Items.Add(LMenusLibrary::Action(Effect->Emitters[Index].Name, EEffectAction::AddEmitterFrom, false, true, FString::Format("{} {}", Entry.Id, Index)));
        }
    }
    return Items;
}

TArray<FMenuItem> LEffectEditorLibrary::BuildEmitterMenu(FEffectEditorData& Data)
{
    TArray<FMenuItem> Items;
    const FParticleEmitter* const Emitter = FindEmitter(Data);
    if (Emitter == nullptr)
    {
        return Items;
    }
    Items.Add(LMenusLibrary::Action(Emitter->bOn ? "Leave Out" : "Use Again", EEffectAction::SwitchEmitter));
    Items.Add(LMenusLibrary::Action("Bring Forward", EEffectAction::BringForward, false, Data.Emitter + 1 < Data.Effect.Emitters.Num()));
    Items.Add(LMenusLibrary::Action("Send Back", EEffectAction::SendBack, false, Data.Emitter > 0));
    FMenuItem Duplicate = LMenusLibrary::Action("Duplicate", EEffectAction::DuplicateEmitter);
    Duplicate.Shortcut = "Ctrl D";
    Items.Add(MoveTemp(Duplicate));
    FMenuItem Delete = LMenusLibrary::Action("Delete", EEffectAction::DeleteEmitter);
    Delete.Shortcut = "Del";
    Delete.Tone = EUITone::Error;
    Items.Add(MoveTemp(Delete));
    return Items;
}

TArray<FMenuItem> LEffectEditorLibrary::BuildModuleMenu(EParticleGroup Group)
{
    TArray<FMenuItem> Items;
    for (const FKindEntry& Entry : LReflectionLibrary::GetKind<FParticleModule>().GetEntries())
    {
        TAnyOf<FParticleModule> Sample;
        Sample.SetType(*Entry.Type);
        if (Sample.Get()->GetGroup() == Group)
        {
            Items.Add(LMenusLibrary::Action(Entry.Type->Struct->DisplayName, EEffectAction::AddModule, false, true, Entry.Name, Entry.Type->Struct->Tooltip));
        }
    }
    return Items;
}

TArray<FMenuItem> LEffectEditorLibrary::BuildLookMenu(FEffectEditorData& Data)
{
    TArray<FMenuItem> Items;
    const FParticleEmitter* const Emitter = FindEmitter(Data);
    for (const FKindEntry& Entry : LReflectionLibrary::GetKind<FParticleLook>().GetEntries())
    {
        const bool bNow = Emitter != nullptr && Emitter->Look.GetStruct() == Entry.Type->Struct;
        Items.Add(LMenusLibrary::Action(Entry.Type->Struct->DisplayName, EEffectAction::ChangeLook, bNow, true, Entry.Name, Entry.Type->Struct->Tooltip));
    }
    return Items;
}

void LEffectEditorLibrary::MoveEmitter(FEffectEditorData& Data, int32 From, int32 To)
{
    TArray<FParticleEmitter>& Emitters = Data.Effect.Emitters;
    if (From == To || !Emitters.IsValidIndex(From) || !Emitters.IsValidIndex(To))
    {
        return;
    }
    FParticleEmitter Moved = MoveTemp(Emitters[From]);
    Emitters.RemoveAt(From);
    Emitters.Insert(MoveTemp(Moved), To);
    Data.Emitter = To;
    MarkChanged(Data);

    // The particles there belong to the emitters by their places
    Restart(Data);
}

void LEffectEditorLibrary::RunAction(FEffectEditorData& Data, IEditorContext& Editor, const FMenuItem& Item)
{
    TArray<FParticleEmitter>& Emitters = Data.Effect.Emitters;
    FParticleEmitter* const Emitter = FindEmitter(Data);
    const auto Add = [&Data, &Emitters](FParticleEmitter Added, int32 Place)
    {
        Emitters.Insert(MoveTemp(Added), Place);
        Data.Emitter = Place;
        MarkChanged(Data);
        Restart(Data);
    };
    switch (static_cast<EEffectAction>(Item.Action))
    {
    case EEffectAction::AddEmitter:
        Add(FEffect::MakeNew().Emitters[0], Emitters.Num());
        break;
    case EEffectAction::AddEmitterFrom:
    {
        const TArray<FString> Words = Item.Value.Split(" ", true);
        const TOptional<FAssetId> Id = Words.Num() == 2 ? FAssetId::Parse(Words[0]) : TOptional<FAssetId>();
        const FEffect* const From = Id.IsSet() ? Editor.GetApplication().GetSubsystem<SDataLibrarySubsystem>().Find<FEffect>(Id.GetValue()) : nullptr;
        const int32 Index = Words.Num() == 2 ? Words[1].ToInt32().Get(IndexNone) : IndexNone;
        if (From != nullptr && From->Emitters.IsValidIndex(Index))
        {
            Add(From->Emitters[Index], Emitters.Num());
        }
        break;
    }
    case EEffectAction::DuplicateEmitter:
        if (Emitter != nullptr)
        {
            Add(*Emitter, Data.Emitter + 1);
        }
        break;
    case EEffectAction::DeleteEmitter:
        if (Emitter != nullptr)
        {
            Emitters.RemoveAt(Data.Emitter);
            MarkChanged(Data);
            Restart(Data);
        }
        break;
    case EEffectAction::SwitchEmitter:
        if (Emitter != nullptr)
        {
            Emitter->bOn = !Emitter->bOn;
            MarkChanged(Data);
        }
        break;
    case EEffectAction::BringForward:
        MoveEmitter(Data, Data.Emitter, Data.Emitter + 1);
        break;
    case EEffectAction::SendBack:
        MoveEmitter(Data, Data.Emitter, Data.Emitter - 1);
        break;
    case EEffectAction::AddModule:
        for (const FKindEntry& Entry : LReflectionLibrary::GetKind<FParticleModule>().GetEntries())
        {
            if (Emitter != nullptr && Entry.Name == Item.Value)
            {
                Emitter->Modules.Emplace().SetType(*Entry.Type);
                MarkChanged(Data);
            }
        }
        break;
    case EEffectAction::ChangeLook:
        for (const FKindEntry& Entry : LReflectionLibrary::GetKind<FParticleLook>().GetEntries())
        {
            if (Emitter != nullptr && Entry.Name == Item.Value && Emitter->Look.GetStruct() != Entry.Type->Struct)
            {
                // What both have stays, such as the texture and the blend
                TAnyOf<FParticleLook> Look;
                Look.SetType(*Entry.Type);
                if (Emitter->Look.IsSet())
                {
                    LReflectionLibrary::CopyShared(*Look.GetStruct(), Look.GetAddress(), *Emitter->Look.GetStruct(), Emitter->Look.GetAddress());
                }
                Emitter->Look = MoveTemp(Look);
                MarkChanged(Data);
            }
        }
        break;
    }
}

TOptional<FPlacedEntity> LEffectEditorLibrary::GetPlaced(IEditorContext&, const FAssetEntry& Entry)
{
    FPlacedEntity Entity;
    Entity.Name = MAssetRegistry::GetDisplayName(Entry);
    Entity.AddComponent("Effect");
    Entity.SetText("Effect.Effect", Entry.Id.ToString());
    return Entity;
}
