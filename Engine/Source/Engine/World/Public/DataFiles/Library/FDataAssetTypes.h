#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"

// Asset types of a project or a module whose files hold one struct
class FDataAssetTypes final
{
public: // Functions
    FDataAssetTypes() = delete;

    /**
     * Registers the type of asset whose files hold a StructType, and gives its name: that of the struct without its F.
     * Its label and summary are the DisplayName and Tooltip of the struct, unless Look, which has the icon and the color, sets them
     */
    template <typename StructType>
    static FName Register(class MAssetTypes& AssetTypes, FAssetTypeDesc Look = FAssetTypeDesc())
    {
        static const FFileForm Form = FFileForm(FReflection::GetStruct<StructType>());
        return Register(AssetTypes, Form, MoveTemp(Look));
    }

private: // Functions
    // What the files of a type hold, kept as long as the program runs
    struct FFileForm final
    {
        /** The form of files that hold a value of InStruct */
        explicit FFileForm(const FStructInfo& InStruct);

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
    static FName Register(class MAssetTypes& AssetTypes, const FFileForm& Form, FAssetTypeDesc Look);
};
