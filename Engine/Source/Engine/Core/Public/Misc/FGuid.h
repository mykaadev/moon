#pragma once

#include "CoreTypes.h"
#include "Strings/FString.h"
#include "Strings/FStringView.h"
#include "Templates/TOptional.h"
#include "Templates/TypeHash.h"

#include <compare>
#include <format>
#include <string_view>

// A 128-bit globally unique identifier. New identifiers are random (version 4 UUIDs), so
// two that are created anywhere do not collide in practice. The text form is
// "xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx" with lowercase hex digits.
//
// A default-constructed FGuid is all zeros and is not valid
struct FGuid final
{
    /** Bits 127 to 96 */
    uint32 A = 0;

    /** Bits 95 to 64 */
    uint32 B = 0;

    /** Bits 63 to 32 */
    uint32 C = 0;

    /** Bits 31 to 0 */
    uint32 D = 0;

    /** A new random identifier */
    [[nodiscard]] static FGuid NewGuid();

    /** A valid identifier made from Hash alone: the same hash always gives the same identifier */
    [[nodiscard]] static FGuid FromHash(uint64 Hash);

    /** Reads the standard text form. Accepts uppercase and lowercase hex digits. Empty when Text is not a GUID */
    [[nodiscard]] static TOptional<FGuid> Parse(FStringView Text);

    /** The standard text form */
    [[nodiscard]] FString ToString() const;

    /** False only for the all-zero identifier */
    [[nodiscard]] constexpr bool IsValid() const { return (A | B | C | D) != 0; }

    /** A hash of the identifier, for hashed containers */
    [[nodiscard]] constexpr uint64 GetTypeHash() const
    {
        return HashCombine((static_cast<uint64>(A) << 32) | B, (static_cast<uint64>(C) << 32) | D);
    }

    /** True when both identifiers are the same */
    [[nodiscard]] constexpr bool operator==(const FGuid& Other) const = default;

    /** Order of two identifiers, for sorting */
    [[nodiscard]] constexpr auto operator<=>(const FGuid& Other) const = default;
};

// Lets FGuid values appear in format strings, in the standard text form
template <>
struct std::formatter<FGuid> : std::formatter<std::string_view>
{
    /** Writes the text form */
    template <typename FormatContextType>
    typename FormatContextType::iterator format(const FGuid& Value, FormatContextType& Context) const
    {
        return std::formatter<std::string_view>::format(Value.ToString().View().ToStdView(), Context);
    }
};
