#pragma once

#include "Application/Insights/Types/FInsightsData.h"
#include "Core/CoreMinimal.h"

// The live link between programs through files in the traces folder's Live folder
class LInsightsLinkLibrary final
{
public: // Functions
    LInsightsLinkLibrary() = delete;

    /** Names this program Program, here and in other programs' Sessions lists, which share the folder LiveDirectory */
    static void Start(FInsightsData& Data, const FString& Program, FStringView LiveDirectory);

    /** Waits for the writing job and removes this program's live file */
    static void Stop(FInsightsData& Data, class MJobSystem& Jobs);

    /** Listens, answers a listener, and watches other programs' live files, once a second of Now */
    static void Update(FInsightsData& Data, class MJobSystem& Jobs, double Now);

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

    /** Reads the Listening file; true while another program listens, also when this one does */
    [[nodiscard]] static bool IsListened(FInsightsData& Data, FStringView Folder, double Now);

    /** Records the channels that a listener wrote as Text */
    static void TakeChannels(FInsightsData& Data, FStringView Text);

    /** Writes this program's newest frames to its live file on a worker */
    static void Publish(FInsightsData& Data, class MJobSystem& Jobs, FStringView Folder, bool bListened);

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
