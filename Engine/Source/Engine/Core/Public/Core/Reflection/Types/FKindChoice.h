#pragma once

#include "Core/Reflection/Types/FAnyValue.h"

// Something that people can pick for a value of a kind. It is a type of the kind; or for a type that Shows what it holds, a type of what it holds
struct FKindChoice final
{
public: // Functions
    /** What names it: that of the type, such as "Delay", with that of what it holds, such as "Do.PlaySound" */
    [[nodiscard]] FString GetName() const;

    /** The struct that people see */
    [[nodiscard]] const FStructInfo& GetStruct() const { return *(Inner != nullptr ? Inner : Type)->Type->Struct; }

    /** True when Value holds this */
    [[nodiscard]] bool IsIn(const FAnyValue& Value) const;

    /** Makes Value hold this; it keeps the values of the properties that both have */
    void PutIn(FAnyValue& Value) const;

public: // Variables
    /** The type of the kind */
    const FKindEntry* Type = nullptr;

    /** The type of what it holds, or null for a type that shows itself */
    const FKindEntry* Inner = nullptr;
};
