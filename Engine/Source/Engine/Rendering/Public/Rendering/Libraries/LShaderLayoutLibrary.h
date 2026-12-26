#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Templates/Types/TMemberTypes.h"

#include <array>

// Checks while compiling that a C++ struct places fields where its shader's struct does
class LShaderLayoutLibrary final
{
public: // Types
    /** One field of a shader's struct */
    struct FField
    {
        /** The struct's name in the shader */
        const char* Struct = "";

        /** The field's name */
        const char* Name = "";

        /** Its offset from the struct's start, in bytes */
        uint32 Offset = 0;

        /** Its size in bytes */
        uint32 Size = 0;
    };

    /** Where one C++ member lies */
    struct FPlace
    {
        /** Its offset from the struct's start, in bytes */
        uint32 Offset = 0;

        /** Its size in bytes */
        uint32 Size = 0;
    };

public: // Functions
    LShaderLayoutLibrary() = delete;

    /** True when each field of the shader struct ShaderStruct, but padding, has a member of Type at its offset that ends before the next */
    template <typename Type, size_t Count>
    [[nodiscard]] static consteval bool Matches(const FField (&Fields)[Count], FStringView ShaderStruct)
    {
        return MatchesPlaces(Fields, ShaderStruct, GetPlaces(TMemberTypes<Type>()));
    }

private:
    /** The places that members of MemberTypes take in a struct, each aligned after the one before */
    template <typename... MemberTypes>
    [[nodiscard]] static consteval std::array<FPlace, sizeof...(MemberTypes)> GetPlaces(TTypeList<MemberTypes...>)
    {
        std::array<FPlace, sizeof...(MemberTypes)> Places = std::array<FPlace, sizeof...(MemberTypes)>();
        uint32 End = 0;
        size_t Index = 0;
        ((End = (End + alignof(MemberTypes) - 1) / alignof(MemberTypes) * alignof(MemberTypes), Places[Index++] = FPlace(End, sizeof(MemberTypes)), End += sizeof(MemberTypes)), ...);
        return Places;
    }

    /** True when each field of ShaderStruct but padding has a member at its offset that ends before the next field */
    template <size_t Count, size_t MemberCount>
    [[nodiscard]] static consteval bool MatchesPlaces(const FField (&Fields)[Count], FStringView ShaderStruct, const std::array<FPlace, MemberCount>& Places)
    {
        int32 Checked = 0;
        for (size_t Index = 0; Index < Count; ++Index)
        {
            // Copied by value, as constant evaluation rejects checked builds' null tests on references
            const FField Field = Fields[Index];
            if (ShaderStruct != FStringView(Field.Struct) || IsPadding(Field.Name))
            {
                continue;
            }
            uint32 Gap = Field.Size;
            for (size_t Next = Index + 1; Next < Count; ++Next)
            {
                const FField After = Fields[Next];
                if (ShaderStruct != FStringView(After.Struct))
                {
                    continue;
                }
                if (!IsPadding(After.Name))
                {
                    Gap = After.Offset - Field.Offset;
                    break;
                }
                Gap = After.Offset + After.Size - Field.Offset;
            }
            bool bFound = false;
            for (const FPlace& Place : Places)
            {
                bFound = bFound || (Place.Offset == Field.Offset && Place.Size <= Gap);
            }
            if (!bFound)
            {
                return false;
            }
            ++Checked;
        }
        return Checked > 0;
    }

    /** True for a field that only pads */
    [[nodiscard]] static consteval bool IsPadding(FStringView Name) { return Name.StartsWith("Unused"); }
};
