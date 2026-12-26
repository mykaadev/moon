#pragma once

#include "Authoring/Texts/Types/FTextFile.h"
#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"

/**
 * Finds every text for players in the files of a project: properties marked Localized in scenes, prefabs, data assets and the
 * defaults of C++, the texts of widgets, and MTEXT in the project's code. Worker threads read the files in small parts, and a
 * file that did not change is not read again. Unsaved changes do not count. Every module must be registered before it starts
 */
class MProjectTextSearch final
{
public: // Functions
    /** A search in the assets of InAssets and the code in InSourceDirectory, the project's Source folder; empty for none. All of them must outlive it */
    MProjectTextSearch(const class MAssetRegistry& InAssets, const class MComponentRegistry& InTypes, FStringView InSourceDirectory, class MJobSystem& InJobs);

    /** Waits for the files that are being read */
    ~MProjectTextSearch();

    MProjectTextSearch(const MProjectTextSearch&) = delete;
    MProjectTextSearch& operator=(const MProjectTextSearch&) = delete;

    /** Has the next Update look for changed files; one that runs already is followed by another. The first search needs no call */
    void Refresh() { bWanted = true; }

    /** Goes on with the search without waiting; call once per frame on the main thread */
    void Update();

    /** Returns when the search is over, for a tool without frames */
    void Finish();

    /** True while a search runs or is wanted */
    [[nodiscard]] bool IsBusy() const { return bWanted || Step != EStep::Idle; }

    /** The texts that the last whole search found; empty before that */
    [[nodiscard]] const FProjectTexts& GetTexts() const { return *Texts; }

    /** How often GetTexts changed. A search that finds the same as the one before does not count */
    [[nodiscard]] uint64 GetChangeCount() const { return ChangeCount; }

    /** How many files the searches read so far */
    [[nodiscard]] int32 GetReadCount() const { return ReadCount; }

private: // Types
    /** What a search does now */
    enum class EStep : uint8
    {
        Idle,    // Nothing
        List,    // Lists the files of each source
        Read,    // Reads the files that changed
        Combine, // Makes one list of what all files hold
    };

private: // Functions
    /** Copies what the main thread knows, the assets and the files known already */
    void Begin();

    /** Starts the next part of Step on the worker threads, or the first part of the step after it */
    void StartPart();

    /** Fills Source.Files, with what is known already of a file that is as it was; runs on a worker thread */
    void ListFiles(FTextSource& Source) const;

    /** Reads File of Source; runs on a worker thread */
    void ReadFile(const FTextSource& Source, FTextFile& File) const;

    /** Fills NextTexts with what all files hold, and frees what the search needs no more; runs on a worker thread */
    void Combine();

    /** Adds Found, whose places are in Asset and File, to NextTexts; Owner is the name that these places start with */
    void AddFound(const FFoundTexts& Found, FStringView Owner, FAssetId Asset, FStringView File);

    /** Adds the mistakes in the braces of the texts to NextTexts, and sorts the texts */
    void FinishTexts();

private: // Variables
    /** The project's assets */
    const class MAssetRegistry& Assets;

    /** The component types and the structs of data assets */
    const class MComponentRegistry& Types;

    /** The project's Source folder; empty for none */
    FString SourceDirectory;

    /** The worker threads */
    class MJobSystem& Jobs;

    /** The part that runs now */
    FJobHandle Job;

    /** What the search does now */
    EStep Step = EStep::Idle;

    /** True when a search must start */
    bool bWanted = true;

    /** How many sources or files the step started with so far */
    int32 Started = 0;

    /** The sources of the search that runs */
    TArray<FTextSource> Sources;

    /** The files of the last search, by path; changes only while Combine runs */
    TMap<FString, FTextFile> Known;

    /** The files of Sources that the search must read */
    TArray<FUnreadTextFile> Unread;

    /** What the last whole search found */
    TUniquePtr<FProjectTexts> Texts;

    /** What the search that runs makes; after it what Texts were before, which can be long, for the next one to free on a worker thread */
    TUniquePtr<FProjectTexts> NextTexts;

    /** True when NextTexts are other ones than Texts */
    bool bNewTexts = false;

    /** How often Texts changed */
    uint64 ChangeCount = 0;

    /** How many files were read */
    int32 ReadCount = 0;
};
