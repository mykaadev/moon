#pragma once

#include "Core/CoreMinimal.h"

// Lines of text between two programs of the same person on this computer. One listens and one connects at a time. No call
// waits: each one does what it can now, so a program can look every frame
class MLocalPipe final
{
public: // Functions
    /** The name of the pipe that serves Purpose for the folder Folder, the same in each program */
    [[nodiscard]] static FString MakeName(FStringView Purpose, FStringView Folder);

    /** Opens the pipe Name for others to connect; fails when another program has it */
    [[nodiscard]] static TResult<TUniquePtr<MLocalPipe>> Listen(FStringView Name);

    /** Connects to the program that listens at Name; fails when none does, when it is busy or when another person started it */
    [[nodiscard]] static TResult<TUniquePtr<MLocalPipe>> Connect(FStringView Name);

    /** Whether a program listens at Name, busy or not */
    [[nodiscard]] static bool Exists(FStringView Name);

    /** Closes the pipe */
    ~MLocalPipe();

    MLocalPipe(const MLocalPipe&) = delete;
    MLocalPipe& operator=(const MLocalPipe&) = delete;

    /** Sends and receives what can go now; false while nobody is at the other end */
    bool Update();

    /** The next complete line that arrived, or unset */
    [[nodiscard]] TOptional<FString> ReadLine();

    /** Sends Line, which holds no line break; what does not fit now follows in later updates */
    void WriteLine(FStringView Line);

    /** Whether everything written has left this program */
    [[nodiscard]] bool IsSent() const { return Outgoing.IsEmpty(); }

    /** Ends the connection, and listens for the next when this side listens */
    void Disconnect();

private:
    /** Constructor */
    MLocalPipe(void* InHandle, bool bInListens);

    /** The person who runs this program, as Windows writes accounts; empty when it cannot tell */
    [[nodiscard]] static FString GetUser();

    /** Moves the text that arrived into Incoming; false when the other end closed or sent a line that is too long */
    bool Receive();

    /** Sends the first part of Outgoing; false when the other end closed */
    bool Send();

private: // Variables
    /** The most bytes of one line; a longer one ends the connection */
    static constexpr int32 MaxLine = 64 * 1024 * 1024;

    /** The system's handle of the pipe */
    void* Handle = nullptr;

    /** Whether this side waits for others */
    bool bListens = false;

    /** Whether somebody is at the other end */
    bool bConnected = false;

    /** Text that arrived and was not read yet */
    FString Incoming;

    /** Text that still has to go */
    FString Outgoing;
};
