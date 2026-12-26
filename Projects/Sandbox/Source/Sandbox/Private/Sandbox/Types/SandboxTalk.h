#pragma once

#include "Assets/Types/FAssetId.h"
#include "Flows/Types/FFlow.h"
#include "GameUI/Types/FGameUIAssetTypes.h"

// What a player can answer to a line
struct MSTRUCT(DisplayName("Answer")) FSandboxAnswer final
{
    /** The name of its pin */
    MPROPERTY(AutoId)
    FString Id;

    MPROPERTY(EditAnywhere, Localized("Talk"))
    FString Text;
};

// Somebody says a line, and the flow waits for the answer. It is in the menu of every flow, as each step of a project is
struct MSTRUCT(DisplayName("Say"), Tooltip("Somebody says a line, and waits for the answer of the player")) FSandboxSayStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, Localized("Talk"))
    FString Line;

    MPROPERTY(EditAnywhere, Tooltip("What the player can answer, each with its own way on. Without any, the player goes on at Exit"))
    TArray<FSandboxAnswer> Answers;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update([[maybe_unused]] MFlowRun& Flow) const override {}
    void AddAnswers(MFlowRun& Flow, TArray<FFlowAnswer>& Out) const override;
    [[nodiscard]] FStringView GetSkipExit() const override { return FStringView(); }
};

// A talk is a flow with a speaker and a screen: a type of asset that the Sandbox makes for itself
struct MSTRUCT(DisplayName("Talk"), Tooltip("what somebody says, and what the player can answer")) FSandboxTalk final : public FFlow
{
    MPROPERTY(EditAnywhere, Localized("Talk.Names"), Tooltip("The name above the lines"))
    FString Speaker;

    MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Widget), Tooltip("Shows Speaker, Line and the buttons Answer0 to Answer3"))
    FAssetId Screen;
};
