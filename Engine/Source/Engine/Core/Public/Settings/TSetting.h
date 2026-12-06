#pragma once

#include "CoreMinimal.h"
#include "Settings/SettingsTypes.h"

// A registered setting, for reading its value. Reading is as cheap as reading a member.
// Valid until the setting is unregistered
template <CSettingValue ValueType>
class TSetting final
{
public: // Functions
    /** An empty handle */
    TSetting() = default;

    /** The value in use */
    [[nodiscard]] const ValueType& Get() const
    {
        ENGINE_CHECKF(Value != nullptr, "TSetting::Get was called on an empty handle.");
        return *Value;
    }

    /** True when the handle refers to a setting */
    [[nodiscard]] bool IsValid() const { return Value != nullptr; }

private:
    // Only the settings hand out handles
    friend class MSettings;

    /** A handle to the value that the settings keep up to date */
    explicit TSetting(const ValueType* InValue)
        : Value(InValue)
    {
    }

private: // Variables
    /** The value, owned by the settings */
    const ValueType* Value = nullptr;
};
