#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Json/Types/FJsonValue.h"

// Reads JSON, such as what another program sends
class LJsonReaderLibrary final
{
public: // Functions
    LJsonReaderLibrary() = delete;

    /** The one value that Text holds; an error says what is wrong and at which character */
    [[nodiscard]] static TResult<FJsonValue> Read(FStringView Text);

private: // Functions
    /** Reads the value at Position, Depth arrays and objects deep, and moves Position past it */
    [[nodiscard]] static TResult<FJsonValue> ReadValue(FStringView Text, int32& Position, int32 Depth);

    /** Reads the array or the object at Position */
    [[nodiscard]] static TResult<FJsonValue> ReadItems(FStringView Text, int32& Position, int32 Depth);

    /** Reads the string at Position, without its quotes and escapes */
    [[nodiscard]] static TResult<FString> ReadString(FStringView Text, int32& Position);

    /** Adds the character that the escape at Position, after its backslash, stands for to Out */
    [[nodiscard]] static TResult<void> ReadEscape(FStringView Text, int32& Position, FString& Out);

    /** The number of the four hexadecimal digits at Position, or unset */
    [[nodiscard]] static TOptional<uint32> ReadHex(FStringView Text, int32& Position);

    /** Reads the number at Position, kept as it was written */
    [[nodiscard]] static TResult<FJsonValue> ReadNumber(FStringView Text, int32& Position);

    /** Moves Position past one digit or more; false when there is none */
    static bool SkipDigits(FStringView Text, int32& Position);

    /** Moves Position past spaces and line breaks */
    static void SkipSpace(FStringView Text, int32& Position);

    /** Moves Position past Expected when it is there; false when it is not */
    static bool Skip(FStringView Text, int32& Position, FStringView Expected);

    /** Adds the character Code to Out as UTF-8 */
    static void AddCharacter(FString& Out, uint32 Code);

private: // Variables
    /** How deep arrays and objects can lie in each other, so that a bad text cannot fill the stack */
    static constexpr int32 MaxDepth = 64;
};
