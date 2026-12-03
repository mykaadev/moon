#pragma once

#include "CoreMinimal.h"
#include "Insights/Data/FInsightsData.h"

#if !ENGINE_BUILD_SHIPPING

// The live link between programs, through files in the traces folder's Live folder: a program
// with Insights on screen listens, and the others write their newest frames for it
class FInsightsLink final
{
public: // Functions
    FInsightsLink() = delete;

    /** Gives this program its name in other programs' Sessions lists */
    static void Start(FInsightsData& Data, const class MApplication& Application);

    /** Waits for the writing job and removes this program's live file */
    static void Stop(FInsightsData& Data, class MApplication& Application);

    /** Listens, answers a listener, and watches other programs' live files, once a second */
    static void Update(FInsightsData& Data, class MApplication& Application);

    /** Other programs' live files, the live ones first */
    [[nodiscard]] static TArray<FInsightsSession> GetSessions(const FInsightsData& Data, double Now);

    /** The folder of the live files */
    [[nodiscard]] static TResult<FString> GetLiveDirectory();

    /** How often the link runs, in seconds */
    static constexpr double BeatSeconds = 1.0;

    /** How long a file counts as live after it last changed, in seconds */
    static constexpr double AliveSeconds = 3.0;

private:
    /** Writes the Listening file with this program's name and channels */
    static void Listen(FInsightsData& Data, FStringView Folder);

    /** Reads the Listening file when it changed, and applies another listener's channels; true while another program listens */
    [[nodiscard]] static bool IsListened(FInsightsData& Data, FStringView Folder, double Now);

    /** Writes this program's newest frames to its live file on a worker, while listened; removes the file after */
    static void Publish(FInsightsData& Data, class MApplication& Application, FStringView Folder, bool bListened);

    /** Notes which live files changed, and removes those that stopped long ago */
    static void WatchLiveFiles(FInsightsData& Data, FStringView Folder, double Now);

    /** This program's live file */
    [[nodiscard]] static FString GetLivePath(const FInsightsData& Data, FStringView Folder);

    /** The channels as bits, one per channel */
    [[nodiscard]] static uint32 GetChannelMask();

    /** How many of the newest frames a live file holds */
    static constexpr int32 PublishedFrames = 300;

    /** How long after its last change a live file is removed, in seconds */
    static constexpr double ForgetSeconds = 30.0;
};

#endif
