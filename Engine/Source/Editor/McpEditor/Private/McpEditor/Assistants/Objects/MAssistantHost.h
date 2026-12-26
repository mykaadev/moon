#pragma once

#include "Core/CoreMinimal.h"

// The editor's end of the pipe: it takes one request at a time, each frame, and closes when nobody may ask
class MAssistantHost final
{
public: // Functions
    /** Constructor. The pipe belongs to the project with the content folder ContentDirectory */
    explicit MAssistantHost(FStringView ContentDirectory);

    /** Closes the pipe */
    ~MAssistantHost();

    MAssistantHost(const MAssistantHost&) = delete;
    MAssistantHost& operator=(const MAssistantHost&) = delete;

    /** Opens the pipe when bOpen, or closes it at once, and sends and receives what can go now */
    void Update(bool bOpen);

    /** A request that arrived and now waits for Answer, or unset */
    [[nodiscard]] TOptional<FString> TakeRequest();

    /** Sends Text as the answer to the request that was taken */
    void Answer(FStringView Text);

    /** True while the program whose request was taken is there and waits for its answer */
    [[nodiscard]] bool IsWaiting() const { return bWaiting; }

    /** True while the pipe is open for others */
    [[nodiscard]] bool IsOpen() const { return Pipe.IsValid(); }

    /** Why the pipe is not open though it should be, or empty */
    [[nodiscard]] const FString& GetProblem() const { return Problem; }

private: // Variables
    /** The seconds between two tries to open the pipe while another editor has it */
    static constexpr double RetrySeconds = 2.0;

    /** The most seconds that a program may stay connected without asking, or without taking its answer */
    static constexpr double IdleSeconds = 5.0;

    /** The name of the pipe */
    FString PipeName;

    /** The pipe, or null while it is closed */
    TUniquePtr<class MLocalPipe> Pipe;

    /** Why the pipe cannot open */
    FString Problem;

    /** When the pipe was last tried, or 0 */
    uint64 TriedAt = 0;

    /** When the program that is connected came or got its answer, or 0 while nobody is */
    uint64 ActiveAt = 0;

    /** True from TakeRequest to Answer, unless the program leaves before */
    bool bWaiting = false;
};
