#pragma once

#include "Core/CoreMinimal.h"

// How the editor reads and writes the values of the engine's own asset types: imports, materials and data files
class LAssetValueTypesLibrary final
{
public: // Functions
    LAssetValueTypesLibrary() = delete;

    /** Registers each of them in Types */
    static void Register(class MAssetValuesRegistry& Types);

private: // Functions
    /** The import settings of Entry, a mesh or a texture */
    [[nodiscard]] static TResult<struct FAssetValues> ReadImport(class IEditorContext& Editor, const struct FAssetEntry& Entry);

    /** The change of Entry's head that gives it the import settings Values */
    [[nodiscard]] static TResult<struct FFileEdit> EditImport(const struct FAssetEntry& Entry, const struct FAssetValues& Values);

    /** The values of the material Entry, with those of the one it is based on */
    [[nodiscard]] static TResult<struct FAssetValues> ReadMaterial(class IEditorContext& Editor, const struct FAssetEntry& Entry);

    /** The values of the data file Entry, of the struct it names */
    [[nodiscard]] static TResult<struct FAssetValues> ReadData(class IEditorContext& Editor, const struct FAssetEntry& Entry);

    /** The change of Entry's data to what MakeText makes of its data now */
    [[nodiscard]] static TResult<struct FFileEdit> EditData(
        const struct FAssetEntry& Entry, const TFunction<FString(const FString& Before)>& MakeText);
};
