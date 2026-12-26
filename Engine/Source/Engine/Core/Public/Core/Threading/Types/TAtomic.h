#pragma once

#include <atomic>

// A value many threads can read and write safely without a mutex
template <typename ValueType>
class TAtomic final
{
public: // Functions
    /** Constructor */
    constexpr TAtomic() = default;

    /** Constructor */
    constexpr TAtomic(ValueType InValue)
        : Value(InValue)
    {
    }

    TAtomic(const TAtomic&) = delete;
    TAtomic& operator=(const TAtomic&) = delete;

    /** The current value */
    [[nodiscard]] ValueType Load() const { return Value.load(); }

    /** Replaces the value with NewValue */
    void Store(ValueType NewValue) { Value.store(NewValue); }

    /** Replaces the value with NewValue and returns the previous value */
    ValueType Exchange(ValueType NewValue) { return Value.exchange(NewValue); }

    /** Stores Desired when the value equals Expected; otherwise Expected gets the current value */
    bool CompareExchange(ValueType& Expected, ValueType Desired) { return Value.compare_exchange_strong(Expected, Desired); }

    /** Adds Amount and returns the previous value. For integer types only */
    ValueType FetchAdd(ValueType Amount) { return Value.fetch_add(Amount); }

    /** The current value */
    operator ValueType() const { return Load(); }

    /** Replaces the value with NewValue */
    TAtomic& operator=(ValueType NewValue)
    {
        Store(NewValue);
        return *this;
    }

private: // Variables
    /** The value */
    std::atomic<ValueType> Value;
};
