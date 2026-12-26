#pragma once

#include "Core/Strings/Types/FName.h"
#include "Core/Style/Types/StyleNames.h"

// The icon of a tool, a panel or a type: one of the engine's own, or a picture of a module by its name, such as
// "Garden.Rose" for the file Resources/Icons/Rose.png of the module Garden
class FUIIcon final
{
public: // Functions
    /** No icon */
    constexpr FUIIcon() = default;

    /** One of the engine's own icons */
    constexpr FUIIcon(EUIIcon InOwn)
        : Own(InOwn)
    {
    }

    /** The picture of a module: the module's name, a point and the file's name without its ending */
    consteval FUIIcon(const char* InName)
        : Name(InName)
    {
    }

    /** True for no icon */
    [[nodiscard]] constexpr bool IsNone() const { return Own == EUIIcon::None && Name.IsEmpty(); }

    /** The engine's own icon, or None for the picture of a module */
    [[nodiscard]] constexpr EUIIcon GetOwn() const { return Own; }

    /** The name of a module's picture; empty for one of the engine's own */
    [[nodiscard]] constexpr FName GetName() const { return Name; }

    /** True when both are the same icon */
    [[nodiscard]] constexpr bool operator==(const FUIIcon& Other) const = default;

private: // Variables
    /** The engine's own icon, or None */
    EUIIcon Own = EUIIcon::None;

    /** The name of a module's picture, or empty */
    FName Name;
};
