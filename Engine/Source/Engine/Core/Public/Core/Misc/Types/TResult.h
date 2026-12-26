#pragma once

#include "Core/Misc/Libraries/LCheckLibrary.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/TFormatString.h"
#include "Core/Templates/Types/TOptional.h"
#include "Core/Templates/Types/Utility.h"

#include <concepts>
#include <type_traits>
#include <utility>
#include <variant>

// Why an operation failed, written for a person to read
struct FError final
{
    /** A full sentence that says what failed and what to do */
    FString Message;
};

/** Builds an FError from a format string */
template <typename... ArgTypes>
[[nodiscard]] FError MakeError(TFormatString<ArgTypes...> Format, ArgTypes&&... Arguments)
{
    return FError(FString::Format(Format, Forward<ArgTypes>(Arguments)...));
}

// The outcome of an operation that can fail: a ValueType value or an FError
template <typename ValueType>
class [[nodiscard]] TResult final
{
public: // Functions
    /** Constructor. A success with Value */
    TResult(const ValueType& Value)
        : Storage(std::in_place_index<0>, Value)
    {
    }

    /** Constructor. A success with Value */
    TResult(ValueType&& Value)
        : Storage(std::in_place_index<0>, MoveTemp(Value))
    {
    }

    /** Constructor. A success with a value that converts to ValueType, such as a TUniquePtr<Derived> */
    template <typename OtherType>
        requires(std::constructible_from<ValueType, OtherType&&>
            && !std::is_same_v<std::remove_cvref_t<OtherType>, ValueType>
            && !std::is_same_v<std::remove_cvref_t<OtherType>, FError>
            && !std::is_same_v<std::remove_cvref_t<OtherType>, TResult>)
    TResult(OtherType&& Value)
        : Storage(std::in_place_index<0>, ValueType(Forward<OtherType>(Value)))
    {
    }

    /** Constructor. A failure with Error */
    TResult(const FError& Error)
        : Storage(std::in_place_index<1>, Error)
    {
    }

    /** Constructor. A failure with Error */
    TResult(FError&& Error)
        : Storage(std::in_place_index<1>, MoveTemp(Error))
    {
    }

    /** True when the operation succeeded */
    [[nodiscard]] bool IsOk() const { return Storage.index() == 0; }

    /** True when the operation failed */
    [[nodiscard]] bool IsError() const { return !IsOk(); }

    /** True when the operation succeeded */
    explicit operator bool() const { return IsOk(); }

    /** The value. Checks that the operation succeeded */
    [[nodiscard]] ValueType& GetValue()
    {
        ENGINE_CHECKF(IsOk(), "TResult::GetValue was called on an error: {}", std::get<1>(Storage).Message);
        return std::get<0>(Storage);
    }

    /** The value. Checks that the operation succeeded */
    [[nodiscard]] const ValueType& GetValue() const
    {
        ENGINE_CHECKF(IsOk(), "TResult::GetValue was called on an error: {}", std::get<1>(Storage).Message);
        return std::get<0>(Storage);
    }

    /** Moves the value out of the result. Checks that the operation succeeded */
    [[nodiscard]] ValueType StealValue() { return MoveTemp(GetValue()); }

    /** The error. Checks that the operation failed */
    [[nodiscard]] const FError& GetError() const
    {
        ENGINE_CHECKF(IsError(), "TResult::GetError was called on a success.");
        return std::get<1>(Storage);
    }

    /** The value. Checks that the operation succeeded */
    [[nodiscard]] ValueType& operator*() { return GetValue(); }

    /** The value. Checks that the operation succeeded */
    [[nodiscard]] const ValueType& operator*() const { return GetValue(); }

    /** The value. Checks that the operation succeeded */
    [[nodiscard]] ValueType* operator->() { return &GetValue(); }

    /** The value. Checks that the operation succeeded */
    [[nodiscard]] const ValueType* operator->() const { return &GetValue(); }

private: // Variables
    /** The value or the error */
    std::variant<ValueType, FError> Storage;
};

// The outcome of an operation that can fail and returns nothing on success
template <>
class [[nodiscard]] TResult<void> final
{
public: // Functions
    /** Constructor. A success */
    TResult() = default;

    /** Constructor. A failure with InError */
    TResult(const FError& InError)
        : Error(InError)
    {
    }

    /** Constructor. A failure with InError */
    TResult(FError&& InError)
        : Error(MoveTemp(InError))
    {
    }

    /** True when the operation succeeded */
    [[nodiscard]] bool IsOk() const { return !Error.IsSet(); }

    /** True when the operation failed */
    [[nodiscard]] bool IsError() const { return Error.IsSet(); }

    /** True when the operation succeeded */
    explicit operator bool() const { return IsOk(); }

    /** The error. Checks that the operation failed */
    [[nodiscard]] const FError& GetError() const
    {
        ENGINE_CHECKF(IsError(), "TResult::GetError was called on a success.");
        return Error.GetValue();
    }

private: // Variables
    /** The error, when the operation failed */
    TOptional<FError> Error;
};

// Returns a TResult's error to the caller and continues on success
#define ENGINE_RETURN_IF_ERROR(...)                                                     \
    do                                                                                  \
    {                                                                                   \
        if (const auto& ReturnedIfError = (__VA_ARGS__); ReturnedIfError.IsError())     \
        {                                                                               \
            return ReturnedIfError.GetError();                                          \
        }                                                                               \
    } while (false)
