#pragma once

#include "Autosave/Data/FAutosaveData.h"
#include "CoreMinimal.h"

// Keeps a safety copy of unsaved work beside the project, and brings it back after a crash
class FAutosaves final
{
public: // Functions
    FAutosaves() = delete;

    /** Registers the setting; an editor that a person uses starts copying */
    static void Start(FAutosaveData& Data, class MEditor& Editor);

    /** Ends the copies; work that nobody chose about yet stays */
    static void Stop(FAutosaveData& Data, class MEditor& Editor);

    /** Copies the work when it is time, and removes the copy when all is saved */
    static void Update(FAutosaveData& Data, class MEditor& Editor);

    /** Copies the work at once when an editor that copies has unsaved work, such as before Play */
    static void CopyBefore(FAutosaveData& Data, class MEditor& Editor);

    /** Copies the unsaved work now; how many documents have some */
    static int32 Copy(FAutosaveData& Data, class MEditor& Editor);

    /** Reads the copy that an editor left and asks what to do with it; false without one */
    static TResult<bool> Find(FAutosaveData& Data, class MEditor& Editor);

    /** True when a copy could be brought back now: there is one, and nothing is unsaved */
    [[nodiscard]] static bool CanFind(const FAutosaveData& Data, class MEditor& Editor);

    /** Opens what was open and puts the unsaved work back; the files stay as they are */
    static TResult<void> Restore(FAutosaveData& Data, class MEditor& Editor);

    /** Throws the copy away */
    static void Discard(FAutosaveData& Data, class MEditor& Editor);

private:
    /** The file of the copy; a scripted editor has its own */
    [[nodiscard]] static FString GetFile(const FAutosaveData& Data, class MEditor& Editor);

    /** Takes the project's lock and looks for work that a crash left; false while another editor has it */
    [[nodiscard]] static bool TakeLock(FAutosaveData& Data, class MEditor& Editor);

    /** A number that changes whenever the documents or their unsaved work do */
    [[nodiscard]] static uint64 GetState(class MEditor& Editor);

    /** How many documents have unsaved work */
    [[nodiscard]] static int32 CountUnsaved(class MEditor& Editor);

    /** Puts the work of one document back */
    [[nodiscard]] static TResult<void> RestoreDocument(class MEditor& Editor, const FSceneBackup& Backup);

    /** Removes the copy's file, after the one being written */
    static void RemoveFile(FAutosaveData& Data, class MEditor& Editor);

    /** The seconds between copies, or 0 when they are off */
    [[nodiscard]] static double GetInterval(const FAutosaveData& Data);

private: // Constants
    /** The setting's name */
    static constexpr FStringView IntervalName = "editor.AutosaveInterval";

    /** How long the work must rest before a copy, in seconds */
    static constexpr double RestSeconds = 2.0;
};
