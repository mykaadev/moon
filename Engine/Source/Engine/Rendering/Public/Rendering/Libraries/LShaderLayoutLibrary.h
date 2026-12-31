#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Templates/Types/TMemberTypes.h"

#include <array>

/** What a shader can ask of the GPU, by its number in SPIR-V */
enum class EShaderCapability : uint32
{
    Shader = 1,
    Geometry = 2,
    Int64 = 11,
    ClipDistance = 32,
    ImageQuery = 50,
    Subgroups = 61,
    SubgroupVote = 62,
    SubgroupArithmetic = 63,
    SubgroupBallot = 64,
    DrawParameters = 4427,
    NonUniform = 5301,
    RuntimeDescriptorArray = 5302,
    NonUniformImages = 5307,
    BufferAddresses = 5347,
};

// Checks while compiling that a C++ struct places fields where its shader's struct does, and what shaders ask of the GPU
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

    /** True when each of Shaders asks the GPU for nothing but what Allowed names */
    template <size_t AllowedCount, size_t... Counts>
    [[nodiscard]] static consteval bool AsksOnly(const EShaderCapability (&Allowed)[AllowedCount], const uint32 (&... Shaders)[Counts])
    {
        return (AsksOnlyIn(Allowed, Shaders, Counts) && ...);
    }

private:
    /** The words before the first instruction of SPIR-V, and the instruction that names a capability */
    static constexpr size_t SpirvHeaderWords = 5;
    static constexpr uint32 CapabilityInstruction = 17;

    /** True when the Count words of Spirv ask for nothing but what Allowed names; what they ask for comes first */
    template <size_t AllowedCount>
    [[nodiscard]] static consteval bool AsksOnlyIn(const EShaderCapability (&Allowed)[AllowedCount], const uint32* Spirv, size_t Count)
    {
        for (size_t Word = SpirvHeaderWords; Word < Count && (Spirv[Word] & 0xFFFF) == CapabilityInstruction; Word += Spirv[Word] >> 16)
        {
            bool bAllowed = false;
            for (const EShaderCapability Each : Allowed)
            {
                bAllowed = bAllowed || Spirv[Word + 1] == static_cast<uint32>(Each);
            }
            if (!bAllowed)
            {
                return false;
            }
        }
        return true;
    }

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
