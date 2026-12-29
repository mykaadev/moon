#pragma once

#include "Core/CoreMinimal.h"

// The structs that a compiled shader reads from memory, and where their fields are. The program fills the same bytes, so a
// shader that was compiled later may only run when its structs are still those that the program was built with
struct FShaderStructs final
{
public: // Functions
    /** Those of Spirv */
    explicit FShaderStructs(TArrayView<const uint32> Spirv);

    /** An error when a struct that both have has its fields in other places than in Built, the shader that is in the program */
    [[nodiscard]] TResult<void> Match(const FShaderStructs& Built) const;

private: // Types
    /** A struct */
    struct FStruct final
    {
        /** Its name; one shader can have several of a name */
        FString Name;

        /** A hash of the names and places of its fields */
        uint64 Fields = 0;

        /** Whether it is in memory, where fields have places */
        bool bPlaced = false;
    };

private: // Variables
    /** The structs, by their ids in the shader */
    TMap<uint32, FStruct> Structs;
};
