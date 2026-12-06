#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUILayout.h"

// Reads and writes layout files, and answers questions about a layout's tree
class FUILayouts final
{
public: // Functions
    FUILayouts() = delete;

    /** Reads a layout file. FileName is used in error messages */
    [[nodiscard]] static TResult<FUILayout> Parse(FStringView Text, FStringView FileName);

    /** Layout as TOML, in a fixed order */
    [[nodiscard]] static FString ToToml(const FUILayout& Layout);

    /** Layout's node with Id, or null */
    [[nodiscard]] static const FUILayoutNode* FindNode(const FUILayout& Layout, int32 Id);

    /** True when Layout's node Id or a node below it is the central area */
    [[nodiscard]] static bool ContainsCentral(const FUILayout& Layout, int32 Id);

    /** The name of Dock as written in files, such as "RightTop" */
    [[nodiscard]] static FStringView GetDockName(EUIDock Dock);

    /** The dock with the name Name, compared without regard to case. Empty for an unknown name */
    [[nodiscard]] static TOptional<EUIDock> FindDock(FStringView Name);
};
