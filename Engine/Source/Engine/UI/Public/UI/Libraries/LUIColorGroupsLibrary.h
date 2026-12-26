#pragma once

#include "Core/CoreMinimal.h"

// An accent a user can pick with one click
struct FUIAccent final
{
    /** The accent with its name for people */
    FUIAccent(FString InName, FColor InColor) : Name(MoveTemp(InName)), Color(InColor) {}

    /** The name shown under the swatch, such as "Iris" */
    FString Name;

    /** The color */
    FColor Color;
};

// Sorts the UI's color tokens into groups for the settings, and names the accents a user can pick
class LUIColorGroupsLibrary final
{
public: // Functions
    LUIColorGroupsLibrary() = delete;

    /** The group of the color token Name, such as "Text" or "Kinds"; the name decides it */
    [[nodiscard]] static FStringView GetGroup(FStringView Name);

    /** Every group, in the order the settings show them */
    [[nodiscard]] static const TArray<FStringView>& GetGroups();

    /** The accents a user can pick; none is a kind or a status color */
    [[nodiscard]] static const TArray<FUIAccent>& GetAccents();

    /** True for tokens that color text, whose contrast on a panel matters */
    [[nodiscard]] static bool IsTextColor(FStringView Name);

    /** The least contrast text needs on its background, as the guidelines for readable text ask */
    static constexpr float MinTextContrast = 4.5f;
};
