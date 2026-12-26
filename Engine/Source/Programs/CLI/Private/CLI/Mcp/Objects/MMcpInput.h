#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Json/Types/FJsonValue.h"

#include <thread>

// The messages of an AI client from standard input, read on a thread of their own, so that a cancel is seen while a call runs
class MMcpInput final
{
public: // Functions
    /** Starts to read */
    MMcpInput();

    /** Waits for the end of the input */
    ~MMcpInput();

    MMcpInput(const MMcpInput&) = delete;
    MMcpInput& operator=(const MMcpInput&) = delete;

    /** The next line, or unset when none waits */
    [[nodiscard]] TOptional<FString> TakeLine();

    /** True when the client closed the input and every line was taken */
    [[nodiscard]] bool HasEnded();

    /** Whether the client gave up on the request Id, or left */
    [[nodiscard]] bool IsCancelled(const FJsonValue& Id);

private: // Functions
    /** Reads lines until the input ends */
    void ReadLines();

private: // Variables
    /** Guards Lines and bEnded */
    MMutex Mutex;

    /** The lines that were not taken yet */
    TArray<FString> Lines;

    /** Whether the client closed the input */
    bool bEnded = false;

    /** The thread that reads. It is made last, when the rest is ready */
    std::thread Reader;
};
