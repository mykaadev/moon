#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// Checks while compiling that a C++ struct places fields where its shader's struct does
class FShaderLayout final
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
    };

public: // Functions
    FShaderLayout() = delete;

    /** True when every field of Type lies where the shader struct ShaderStruct has it */
    template <typename Type, size_t Count>
    [[nodiscard]] static consteval bool Matches(const FField (&Fields)[Count], FStringView ShaderStruct)
    {
#if ENGINE_WITH_REFLECTION
        int32 Matched = 0;
        for (const std::meta::info Member :
            std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked()))
        {
            const FStringView Name(std::meta::identifier_of(Member));
            if (IsPadding(Name))
            {
                continue;
            }
            // Copied by value, as constant evaluation rejects checked builds' null tests on references
            bool bFound = false;
            uint32 Offset = 0;
            for (size_t Index = 0; Index < Count; ++Index)
            {
                const FField Field = Fields[Index];
                if (ShaderStruct == FStringView(Field.Struct) && Name == FStringView(Field.Name))
                {
                    bFound = true;
                    Offset = Field.Offset;
                }
            }
            if (!bFound || Offset != std::meta::offset_of(Member).bytes)
            {
                return false;
            }
            ++Matched;
        }
        int32 ShaderFields = 0;
        for (size_t Index = 0; Index < Count; ++Index)
        {
            const FField Field = Fields[Index];
            ShaderFields += ShaderStruct == FStringView(Field.Struct) && !IsPadding(Field.Name) ? 1 : 0;
        }
        return Matched == ShaderFields && ShaderFields > 0;
#else
        (void)Fields;
        (void)ShaderStruct;
        return true;
#endif
    }

private:
    /** True for a field that only pads */
    [[nodiscard]] static consteval bool IsPadding(FStringView Name) { return Name.StartsWith("Unused"); }
};
