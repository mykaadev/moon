#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// Checks while compiling that a C++ struct places its fields where a shader's struct does. The
// build writes each shader's fields from the compiler's reflection; fields named Unused are
// padding and are skipped on both sides
//
//     static_assert(FShaderLayout::Matches<FSceneConstants>(MeshLayout, "FSceneConstants"));
class FShaderLayout final
{
public: // Types
    /** One field of a shader's struct */
    struct FField
    {
        /** The struct's name in the shader */
        const char* Struct;

        /** The field's name */
        const char* Name;

        /** Its offset from the struct's start, in bytes */
        uint32 Offset;
    };

public: // Functions
    /** True when every field of Type lies at the offset the shader struct ShaderStruct in Fields gives it, and the shader struct has no other field */
    template <typename Type, size_t Count>
    [[nodiscard]] static consteval bool Matches(const FField (&Fields)[Count], FStringView ShaderStruct)
    {
#if ENGINE_WITH_REFLECTION
        int32 Matched = 0;
        for (const std::meta::info Member : std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked()))
        {
            const FStringView Name(std::meta::identifier_of(Member));
            if (IsPadding(Name))
            {
                continue;
            }
            const FField* Found = nullptr;
            for (const FField& Field : Fields)
            {
                if (ShaderStruct == FStringView(Field.Struct) && Name == FStringView(Field.Name))
                {
                    Found = &Field;
                }
            }
            if (Found == nullptr || Found->Offset != std::meta::offset_of(Member).bytes)
            {
                return false;
            }
            ++Matched;
        }
        int32 ShaderFields = 0;
        for (const FField& Field : Fields)
        {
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
    [[nodiscard]] static consteval bool IsPadding(FStringView Name)
    {
        return Name.StartsWith("Unused");
    }
};
