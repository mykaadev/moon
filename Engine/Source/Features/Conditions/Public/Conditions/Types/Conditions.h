#pragma once

#include "Conditions/Types/FCondition.h"
#include "World/Types/ComponentsTypes.h"

// The conditions that come with the engine

// Compares a value of the graph
struct MSTRUCT(DisplayName("Value"), Tooltip("Compares a value of the graph, such as Speed")) FValueCondition final : public FCondition
{
    MPROPERTY(EditAnywhere, Options("GraphValues"), Tooltip("The name of the value"))
    FString Name;

    MPROPERTY(EditAnywhere)
    EComparison Is = EComparison::Equal;

    MPROPERTY(EditAnywhere, Tooltip("A number, true or false, or a text"))
    FString With = "true";

    [[nodiscard]] bool IsTrue(const FConditionRun& Run) const override;
    [[nodiscard]] FString GetText() const override;
    [[nodiscard]] FString GetNow(const FConditionRun& Run) const override;
    [[nodiscard]] FString FindProblem() const override;
    void AddValueNames(TArray<FString>& Out) const override;
};

// Compares a property of an entity
struct MSTRUCT(DisplayName("Property"), Tooltip("Compares a property of an entity, such as its health")) FPropertyCondition final : public FCondition
{
    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("The name of a child or of any entity. Leave it empty for the one that the graph runs on"))
    FString Who;

    MPROPERTY(EditAnywhere, Options("EntityProperties"))
    FString Property;

    MPROPERTY(EditAnywhere)
    EComparison Is = EComparison::Equal;

    MPROPERTY(EditAnywhere, Tooltip("A number, true or false, or a text"))
    FString With = "true";

    [[nodiscard]] bool IsTrue(const FConditionRun& Run) const override;
    [[nodiscard]] FString GetText() const override;
    [[nodiscard]] FString GetNow(const FConditionRun& Run) const override;
    [[nodiscard]] FString FindProblem() const override;
};

// Looks at how far an entity is
struct MSTRUCT(DisplayName("Near"), Tooltip("Holds while another entity is near")) FNearCondition final : public FCondition
{
    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("The name of the other entity"))
    FString Who;

    MPROPERTY(EditAnywhere, ClampMin(0), Units("cm"))
    float Distance = 200.0f;

    [[nodiscard]] bool IsTrue(const FConditionRun& Run) const override;
    [[nodiscard]] FString GetText() const override;
    [[nodiscard]] FString GetNow(const FConditionRun& Run) const override;
    [[nodiscard]] FString FindProblem() const override;

private: // Functions
    /** How far the entity is, or unset when there is none */
    [[nodiscard]] TOptional<float> FindDistance(const FConditionRun& Run) const;
};

// Holds when all of its conditions do
struct MSTRUCT(DisplayName("All Of"), Tooltip("Holds when all of its conditions do")) FAllCondition final : public FCondition
{
    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FCondition>> Conditions;

    [[nodiscard]] bool IsTrue(const FConditionRun& Run) const override;
    [[nodiscard]] FString GetText() const override;
    [[nodiscard]] FString GetNow(const FConditionRun& Run) const override;
    [[nodiscard]] FString FindProblem() const override;
    void AddValueNames(TArray<FString>& Out) const override;
};

// Holds when one of its conditions does
struct MSTRUCT(DisplayName("Any Of"), Tooltip("Holds when at least one of its conditions does")) FAnyCondition final : public FCondition
{
    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FCondition>> Conditions;

    [[nodiscard]] bool IsTrue(const FConditionRun& Run) const override;
    [[nodiscard]] FString GetText() const override;
    [[nodiscard]] FString GetNow(const FConditionRun& Run) const override;
    [[nodiscard]] FString FindProblem() const override;
    void AddValueNames(TArray<FString>& Out) const override;
};

// Holds when its conditions do not
struct MSTRUCT(DisplayName("Not"), Tooltip("Holds while its condition does not")) FNotCondition final : public FCondition
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FCondition> Condition;

    [[nodiscard]] bool IsTrue(const FConditionRun& Run) const override;
    [[nodiscard]] FString GetText() const override;
    [[nodiscard]] FString GetNow(const FConditionRun& Run) const override;
    [[nodiscard]] FString FindProblem() const override;
    void AddValueNames(TArray<FString>& Out) const override;
};
