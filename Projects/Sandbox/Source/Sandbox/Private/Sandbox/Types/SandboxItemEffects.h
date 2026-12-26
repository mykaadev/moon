#pragma once

#include "Assets/Types/TAssetRef.h"
#include "Audio/Assets/ASoundAsset.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"

// What an item does when it is used: a kind, to which each struct that derives from it belongs
struct MSTRUCT(Kind, DisplayName("Item Effect")) FSandboxItemEffect
{
};

// Gives health back
struct MSTRUCT(DisplayName("Heal"), Category("Body"), Tooltip("Gives health back"), Redirect("Heal")) FSandboxHealEffect final : public FSandboxItemEffect
{
    /** How much health it gives back */
    MPROPERTY(EditAnywhere, ClampMin(1))
    int32 Amount = 10;
};

// Keeps the body warm for a time
struct MSTRUCT(DisplayName("Warm"), Category("Body"), Tooltip("Keeps the body warm for a time"), Redirect("Warm")) FSandboxWarmEffect final : public FSandboxItemEffect
{
    /** How long it lasts */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"))
    float Seconds = 60.0f;
};

// Plays a sound
struct MSTRUCT(DisplayName("Play Sound"), Tooltip("Plays a sound where the player is"), Redirect("PlaySound")) FSandboxSoundEffect final : public FSandboxItemEffect
{
    /** The sound */
    MPROPERTY(EditAnywhere)
    TAssetRef<ASoundAsset> Sound;

    /** How loud it is */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1))
    float Volume = 1.0f;
};

// Runs effects one after the other, each after a wait
struct MSTRUCT(DisplayName("In Turn"), Tooltip("Runs effects one after the other"), Redirect("InTurn")) FSandboxTurnEffect final : public FSandboxItemEffect
{
    /** The wait before each effect */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"))
    float Wait = 1.0f;

    /** The effects, in order */
    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FSandboxItemEffect>> Effects;
};
