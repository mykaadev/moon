#pragma once

#include "Assets/Types/AssetsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"

// Asset types of a project or a module whose files hold one struct
class LDataAssetTypesLibrary final
{
public: // Functions
    LDataAssetTypesLibrary() = delete;

    /**
     * Registers the type of asset whose files hold a StructType, and gives its name: that of the struct without its F.
     * Its label and summary are the DisplayName and Tooltip of the struct, unless Look, which has the icon and the color, sets them.
     * A new file holds what the struct is at first, or what its static function MakeNew gives when it or its base has one
     */
    template <typename StructType>
    static FName Register(class MAssetTypeRegistry& AssetTypes, FAssetTypeDesc Look = FAssetTypeDesc())
    {
        static const FFileForm Form = []()
        {
            const FStructInfo& Struct = LReflectionLibrary::GetStruct<StructType>();
            if constexpr (requires { StructType::MakeNew(); })
            {
                StructType New;
                static_cast<decltype(StructType::MakeNew())&>(New) = StructType::MakeNew();
                return FFileForm(Struct, &New);
            }
            else
            {
                return FFileForm(Struct, Struct.Defaults);
            }
        }();
        return Register(AssetTypes, Form, MoveTemp(Look));
    }

private: // Functions
    // What the files of a type hold, kept as long as the program runs
    struct FFileForm final
    {
        /** The form of files that hold a value of InStruct, and at first the one at New */
        FFileForm(const FStructInfo& InStruct, const void* New);

        /** The struct */
        const FStructInfo& Struct;

        /** The name of its table, and of the asset type */
        FString Key;

        /** The word for an asset of the type in messages, such as "skill tree" */
        FString Noun;

        /** The text of a new file */
        FString NewText;
    };

    /** Registers the type of asset whose files have Form, which lives as long as the program */
    static FName Register(class MAssetTypeRegistry& AssetTypes, const FFileForm& Form, FAssetTypeDesc Look);
};
