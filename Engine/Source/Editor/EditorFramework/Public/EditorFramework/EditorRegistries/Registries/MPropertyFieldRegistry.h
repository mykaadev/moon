#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"

// A field of its own for the values of one struct, in place of a row for each of its properties
struct FPropertyFieldDesc final
{
    /** The name of the struct in C++, such as "FParticleNumber" */
    FName Struct;

    /** Draws the value of Row, Width pixels wide; true when it changed, after OnBeforeEdit */
    TFunction<bool(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width, const FPropertyEditFunction& OnBeforeEdit)> Draw{};
};

// The registry of the structs that have a field of their own in the property grid
class MPropertyFieldRegistry final : public TKeyedRegistry<FPropertyFieldDesc, &FPropertyFieldDesc::Struct>
{
public: // Functions
    /** Gives StructType the field Draw: bool(FStringView Id, StructType& Value, Row, Context, float Width), which changes Value and returns true when it did */
    template <typename StructType, typename DrawType>
    void RegisterField(DrawType Draw)
    {
        FPropertyFieldDesc Desc;
        Desc.Struct = FName::FromRuntime(LReflectionLibrary::GetStruct<StructType>().Name);
        Desc.Draw = [Draw](const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width, const FPropertyEditFunction& OnBeforeEdit)
        {
            StructType Edited = LPropertiesLibrary::Read<StructType>(Row);
            if (!Draw(FStringView(Row.Id), Edited, Row, Context, Width))
            {
                return false;
            }
            LPropertiesLibrary::Write(Row, MoveTemp(Edited), OnBeforeEdit);
            return true;
        };
        Register(MoveTemp(Desc));
    }

    /** The field of Struct, or null when its properties have a row each */
    [[nodiscard]] const FPropertyFieldDesc* FindField(const FStructInfo& Struct) const { return FindDesc(FName::FromRuntime(Struct.Name)); }
};
