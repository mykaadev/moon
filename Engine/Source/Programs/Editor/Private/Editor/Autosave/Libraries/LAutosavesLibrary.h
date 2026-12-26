#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Autosave/Types/FAutosaveData.h"

// Keeps a safety copy of unsaved work beside the project, and brings it back after a crash
class LAutosavesLibrary final
{
public: // Functions
    LAutosavesLibrary() = delete;

    /** Registers the setting; an editor that a person uses starts copying */
    static void Start(FAutosaveData& Data, class MEditor& Editor);

    /** Ends the copies and removes this editor's; what an earlier editor left stays */
    static void Stop(FAutosaveData& Data, class MEditor& Editor);

    /** Copies the work when it is time, and removes the copy when all is saved */
    static void Update(FAutosaveData& Data, class MEditor& Editor);

    /** Copies the work at once when an editor that copies has unsaved work, such as before Play */
    static void CopyBefore(FAutosaveData& Data, class MEditor& Editor);

    /** Copies the unsaved work now; how many documents have some */
    static int32 Copy(FAutosaveData& Data, class MEditor& Editor);

    /** True while this editor may write the project's copy: no other editor does, and no game plays */
    [[nodiscard]] static bool CanCopy(const FAutosaveData& Data, class MEditor& Editor);

    /** Reads the newest copy that an editor left and asks what to do with it; false without one */
    static TResult<bool> Find(FAutosaveData& Data, class MEditor& Editor);

    /** True when a copy could be brought back now: there is one, and nothing is unsaved */
    [[nodiscard]] static bool CanFind(const FAutosaveData& Data, class MEditor& Editor);

    /** Opens what was open and puts the unsaved work back; the files stay as they are. Fails while there is newer unsaved work */
    static TResult<void> Restore(FAutosaveData& Data, class MEditor& Editor);

    /** Throws the copy that is asked about away, and asks about the one before it */
    static void Discard(FAutosaveData& Data, class MEditor& Editor);

    /** Ends the question. The copy stays for the next start, or until Find reads it again */
    static void KeepForLater(FAutosaveData& Data);

private:
    /** The file of this editor's copy; a scripted editor has its own */
    [[nodiscard]] static FString GetFile(const FAutosaveData& Data, class MEditor& Editor);

    /** The folder of the copies that earlier editors left, which no new copy goes over */
    [[nodiscard]] static FString GetKeptFolder(const FAutosaveData& Data, class MEditor& Editor);

    /** A file in Folder that does not exist yet: Name, or Name and a number */
    [[nodiscard]] static FString GetFreeFile(FStringView Folder, FStringView Name);

    /** Moves the copy's file to the kept ones */
    [[nodiscard]] static TResult<void> SetAside(FAutosaveData& Data, class MEditor& Editor);

    /** True when an earlier editor left a copy */
    [[nodiscard]] static bool HasKept(const FAutosaveData& Data, class MEditor& Editor);

    /** Reads the kept copy File, to ask about it */
    [[nodiscard]] static TResult<void> ReadKept(FAutosaveData& Data, const FString& File);

    /** Finds, and logs a copy that cannot be read */
    static void FindOrWarn(FAutosaveData& Data, class MEditor& Editor);

    /** Tells the person that there is kept work, when it cannot be asked about now */
    static void NotifyKept();

    /** Takes the project's lock and asks about work that a crash left; false while another editor has it */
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
