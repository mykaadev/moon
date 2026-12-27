#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Packing/Types/FPackKey.h"
#include "Core/Threading/Objects/MMutex.h"

// Encrypts with AES-256-GCM, which also finds out when the bytes were changed. Any thread can use it
class MCipher final
{
public: // Types
    /** What proves that bytes are as they were when they were sealed */
    using FTag = TStaticArray<uint8, 16>;

public: // Functions
    /** A cipher with Key; an error where the operating system has none */
    [[nodiscard]] static TResult<TUniquePtr<MCipher>> Create(const FPackKey& Key);

    /** Lets go of what it holds of the operating system */
    ~MCipher();

    MCipher(const MCipher&) = delete;
    MCipher& operator=(const MCipher&) = delete;

    /** Encrypts Bytes in place. Number and Salt together are never used twice with one key */
    [[nodiscard]] bool Seal(uint64 Salt, uint32 Number, TArrayView<uint8> Bytes, FTag& OutTag) const;

    /** Decrypts Bytes in place; false when they, Salt, Number or the key are others than when they were sealed */
    [[nodiscard]] bool Open(uint64 Salt, uint32 Number, TArrayView<uint8> Bytes, const FTag& Tag) const;

private: // Functions
    /** Constructor */
    explicit MCipher(const FPackKey& InKey);

    /** Encrypts or decrypts */
    [[nodiscard]] bool Run(bool bSeal, uint64 Salt, uint32 Number, TArrayView<uint8> Bytes, FTag& Tag) const;

    /** A handle of the operating system for the key that no other thread uses now, or null when there is none */
    [[nodiscard]] void* TakeHandle() const;

    /** Lets others use Handle again */
    void GiveHandle(void* Handle) const;

private: // Variables
    /** The key */
    FPackKey Key;

    /** Guards Handles */
    mutable MMutex Mutex;

    /** The handles that no thread uses now */
    mutable TArray<void*> Handles;
};
