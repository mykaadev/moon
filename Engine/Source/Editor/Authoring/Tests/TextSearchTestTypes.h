#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"

// A line that somebody says
struct FTextTestLine final
{
    MPROPERTY(EditAnywhere, Localized("Talk"))
    FString Words;

    MPROPERTY(EditAnywhere)
    FString Speaker;
};

// A kind of acts
struct MSTRUCT(DisplayName("Act")) FTextTestAct
{
};

struct MSTRUCT(DisplayName("Say")) FTextTestSay final : public FTextTestAct
{
    MPROPERTY(EditAnywhere, Localized("Talk.Say"))
    FString Words = "Hello";
};

// An item of a data asset
struct FTextTestItem final
{
    MPROPERTY(EditAnywhere, Localized("Items.Names"))
    FString Title;

    MPROPERTY(EditAnywhere, Localized("Items.Names"))
    TArray<FString> OtherNames;

    MPROPERTY(EditAnywhere)
    FString Code;

    MPROPERTY(EditAnywhere)
    TArray<FTextTestLine> Lines;

    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FTextTestAct>> OnUse;
};

// A sign in a scene
struct CTextTestSignComponent final
{
    MPROPERTY(EditAnywhere, Localized("Signs"))
    FString Words = "Keep out";

    MPROPERTY(EditAnywhere)
    FTextTestLine Back;
};
