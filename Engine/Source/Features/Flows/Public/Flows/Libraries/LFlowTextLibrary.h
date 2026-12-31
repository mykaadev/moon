#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"

// The values that pass between the steps of a flow, as text, so that a save can hold them: "2.5", "true", "[1, 0, 0]"
class LFlowTextLibrary final
{
public: // Functions
    LFlowTextLibrary() = delete;

    /** Value as text. A type of your own needs the ToText of TPropertyType */
    template <typename ValueType>
    [[nodiscard]] static FString Write(const ValueType& Value)
    {
        if constexpr (std::is_same_v<ValueType, FString>)
        {
            return Value;
        }
        else if constexpr (std::is_same_v<ValueType, bool>)
        {
            return Value ? "true" : "false";
        }
        else if constexpr (std::is_same_v<ValueType, int32> || std::is_same_v<ValueType, float>)
        {
            return FString::Format("{}", Value);
        }
        else if constexpr (std::is_same_v<ValueType, FVector2>)
        {
            return FString::Format("[{}, {}]", Value.X, Value.Y);
        }
        else if constexpr (std::is_same_v<ValueType, FVector>)
        {
            return FString::Format("[{}, {}, {}]", Value.X, Value.Y, Value.Z);
        }
        else if constexpr (std::is_same_v<ValueType, FQuat>)
        {
            return FString::Format("[{}, {}, {}, {}]", Value.X, Value.Y, Value.Z, Value.W);
        }
        else
        {
            return TPropertyType<ValueType>::ToText(Value);
        }
    }

    /** The value that Text says; not set when it says none of ValueType */
    template <typename ValueType>
    [[nodiscard]] static TOptional<ValueType> Read(FStringView Text)
    {
        if constexpr (std::is_same_v<ValueType, FString>)
        {
            return FString(Text);
        }
        else if constexpr (std::is_same_v<ValueType, bool>)
        {
            return FString(Text).ToBool();
        }
        else if constexpr (std::is_same_v<ValueType, float>)
        {
            return FString(Text).ToFloat();
        }
        else if constexpr (std::is_same_v<ValueType, int32>)
        {
            // A number that a link brings can have a part after the point
            const TOptional<float> Number = FString(Text).ToFloat();
            return Number.IsSet() ? TOptional<int32>(LMathLibrary::RoundToInt(*Number)) : TOptional<int32>();
        }
        else if constexpr (std::is_same_v<ValueType, FVector2>)
        {
            const TArray<float> Numbers = ReadNumbers(Text);
            return Numbers.Num() == 2 ? TOptional<FVector2>(FVector2(Numbers[0], Numbers[1])) : TOptional<FVector2>();
        }
        else if constexpr (std::is_same_v<ValueType, FVector>)
        {
            const TArray<float> Numbers = ReadNumbers(Text);
            return Numbers.Num() == 3 ? TOptional<FVector>(FVector(Numbers[0], Numbers[1], Numbers[2])) : TOptional<FVector>();
        }
        else if constexpr (std::is_same_v<ValueType, FQuat>)
        {
            const TArray<float> Numbers = ReadNumbers(Text);
            return Numbers.Num() == 4 ? TOptional<FQuat>(FQuat(Numbers[0], Numbers[1], Numbers[2], Numbers[3])) : TOptional<FQuat>();
        }
        else
        {
            return TPropertyType<ValueType>::FromText(Text);
        }
    }

    /** Puts the value that Text says at Value, a number, a flag or a vector of Property; leaves it when Text says none */
    static void ReadInto(const FPropertyInfo& Property, void* Value, FStringView Text);

private: // Functions
    /** The numbers of Text, such as "[1, 0, 0]" or "1, 0"; none when a part is no number */
    [[nodiscard]] static TArray<float> ReadNumbers(FStringView Text);
};
