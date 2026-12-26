#pragma once

#include "Authoring/Texts/Objects/MProjectTextSearch.h"
#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"
#include "LocalizationEditor/Translations/Types/FTranslationFile.h"
#include "LocalizationEditor/Translations/Types/FTranslationJoin.h"
#include "LocalizationEditor/Translations/Types/FTranslationSave.h"
#include "LocalizationEditor/Translations/Types/FTranslationStep.h"

/**
 * The texts of a project with their translations, and the changes that people make to them. It finds the texts, fits the language
 * files to them and writes changes a second later, all on worker threads. What others write to a file meanwhile is joined text by
 * text, a file that cannot be read is never written to, and a change that cannot be saved is kept in the project's Saved folder
 */
class MTranslations final
{
public: // Functions
    /** The translations of the project whose assets are InAssets. All of them must outlive it */
    MTranslations(class MAssetRegistry& InAssets, const class MComponentRegistry& InTypes, class MJobSystem& InJobs);

    /** Saves the changes */
    ~MTranslations();

    MTranslations(const MTranslations&) = delete;
    MTranslations& operator=(const MTranslations&) = delete;

    /** Says that the texts of the project are in the language Code */
    void SetSourceLanguage(FStringView Code);

    /** Has the texts looked for again, as after the code of the project changed */
    void Refresh() { Search.Refresh(); }

    /** Goes on without waiting; call once per frame on the main thread */
    void Update(float DeltaTime);

    /** Returns when the texts are found and every change is saved, or cannot be */
    void Finish();

    /** True once the texts and the languages are there */
    [[nodiscard]] bool IsReady() const { return JoinCount > 0; }

    /** True while texts or files are read */
    [[nodiscard]] bool IsReading() const { return Search.IsBusy() || Join.IsValid() || bJoinWanted; }

    /** True while a file does not have a change yet */
    [[nodiscard]] bool HasEdits() const;

    /** The texts of the project */
    [[nodiscard]] const FProjectTexts& GetTexts() const { return Texts; }

    /** How many categories there are, without the ones inside of others */
    [[nodiscard]] int32 GetCategoryCount() const { return CategoryCount; }

    /** The files of the languages to translate into, by name */
    [[nodiscard]] const TArray<FTranslationFile>& GetLanguages() const { return Languages; }

    /** The file of the source language, which gives its name and the notes; its Asset is invalid when there is none */
    [[nodiscard]] const FTranslationFile& GetSource() const { return Source; }

    /** What translators must know about the text Id; empty for none */
    [[nodiscard]] FString GetNote(const FString& Id) const;

    /** The code of the language that the texts are in */
    [[nodiscard]] const FString& GetSourceLanguage() const { return SourceLanguage; }

    /** The name of that language: what its file says, or its own name when it has no file */
    [[nodiscard]] FString GetSourceName() const;

    /** The language with Code, or null */
    [[nodiscard]] const FTranslationFile* Find(FStringView Code) const;

    /** Grows when the texts or files were read again, so that the places of texts can be others; a change made here does not count */
    [[nodiscard]] uint64 GetJoinCount() const { return JoinCount; }

    /** Makes Words the translation of the text Id into the language Code; empty words take it away */
    TResult<void> SetTranslation(FStringView Code, const FString& Id, FStringView Words);

    /** Makes Note what translators read for the text Id; an empty one takes it away. Makes the file of the source language when there is none */
    TResult<void> SetNote(const FString& Id, FStringView Note);

    /** Takes the translations of Ids, which nothing uses, out of the language Code */
    TResult<void> RemoveUnused(FStringView Code, TArrayView<const FString> Ids);

    /** Makes the file of a language to translate into; Name is its name in its own words */
    TResult<void> AddLanguage(FStringView Code, FStringView Name);

    /** Has the files with translations that went to another id written, so that the game finds them */
    void SaveMoved();

    /** Lets the next change be a step of its own, though it is of the same text */
    void EndStep() { bStepOpen = false; }

    /** The step that Undo or Redo would take, or null */
    [[nodiscard]] const FTranslationStep* GetUndo() const { return Done.IsEmpty() ? nullptr : &Done.Last(); }
    [[nodiscard]] const FTranslationStep* GetRedo() const { return Undone.IsEmpty() ? nullptr : &Undone.Last(); }

    /** Takes the last step back, or does nothing without one */
    TResult<void> Undo() { return MoveStep(Done, Undone, true); }

    /** Makes the last step that Undo took back again, or does nothing without one */
    TResult<void> Redo() { return MoveStep(Undone, Done, false); }

    /** What people have to know since the last call, a sentence each */
    [[nodiscard]] TArray<FString> TakeMessages();

private: // Functions
    /** Wants the texts or the files again when assets changed */
    void FollowAssets();

    /** Starts to put the texts and the files together */
    void StartJoin();

    /** Reads the files of Out and fits them to the texts of the search; runs on a worker thread */
    void RunJoin(FTranslationJoin& Out) const;

    /** Finds the language of each file in Out, and which of them is the source language */
    static void SortFiles(FTranslationJoin& Out);

    /** Returns when the job is over and what it made is shown */
    void FinishJob();

    /** Shows what RunJoin made; does nothing without it */
    void FinishJoin();

    /** Keeps what people changed here and others changed in the file, and gives each a way back */
    void KeepBoth(const TArray<FTranslationChange>& Both);

    /** Starts to write the first file whose time has come; with bNow every change is due */
    void StartSave(bool bNow);

    /** Starts to write File */
    void StartSave(const FTranslationFile& File);

    /** Writes the file; runs on a worker thread */
    static void RunSave(FTranslationSave& Out);

    /** Takes in how RunSave went; does nothing without it */
    void FinishSave();

    /** Tries to save every change while the caller waits */
    void SaveNow();

    /** Every file, that of the source language last */
    [[nodiscard]] TArray<FTranslationFile*> GetFiles();

    /** The file Asset, also that of the source language, or null */
    [[nodiscard]] FTranslationFile* FindFile(FAssetId Asset);

    /** The language Code, ready to be changed */
    [[nodiscard]] TResult<FTranslationFile*> FindToChange(FString Code);

    /** Why nothing can be written to File now */
    [[nodiscard]] TResult<void> CheckCanChange(const FTranslationFile& File) const;

    /** Puts Entry in place of the entry of the text Id, as a step to undo; typing into the same text is one step */
    void Change(FTranslationFile& File, const FString& Id, const TOptional<FLanguageText>& Entry, FStringView Label);

    /** Makes Changes in File, or takes them back with bBack, and has the file saved */
    void PutEntries(FTranslationFile& File, const TArray<FTranslationChange>& Changes, bool bBack);

    /** Adds Step to the ones to undo */
    void AddStep(FTranslationStep Step);

    /** Takes the last step of From back or makes it again, and keeps what was there instead in To */
    TResult<void> MoveStep(TArray<FTranslationStep>& From, TArray<FTranslationStep>& To, bool bBack);

    /** Makes the asset of the language Code, unless a file that nobody can read may be it */
    TResult<void> CreateFile(FStringView Code, FStringView Name);

    /** Writes the changes of File, which its own file cannot take now, where the next start finds them */
    void KeepEdits(const FTranslationFile& File);

    /** Puts what KeepEdits wrote for File back into it */
    void TakeKeptEdits(FTranslationFile& File);

    /** Where KeepEdits writes the changes of the language Code */
    [[nodiscard]] FString GetKeptPath(FStringView Code) const;

private: // Variables
    /** The seconds between the last change and its save, and before another try after one that failed */
    static constexpr float SaveDelay = 1.0f;
    static constexpr float RetryDelay = 5.0f;

    /** The project's assets */
    class MAssetRegistry& Assets;

    /** The worker threads */
    class MJobSystem& Jobs;

    /** The folder of the project */
    FString ProjectDirectory;

    /** Finds the texts */
    MProjectTextSearch Search;

    /** The change count of Assets that was looked at last */
    uint64 AssetsCount = 0;

    /** The change count of Search that Texts are from */
    uint64 TextsCount = 0;

    /** The texts, and how many categories they are in */
    FProjectTexts Texts;
    int32 CategoryCount = 0;

    /** The languages to translate into, by name */
    TArray<FTranslationFile> Languages;

    /** The file of the source language */
    FTranslationFile Source;

    /** The code of the source language, and the one that Texts and Languages are for */
    FString SourceLanguage = "en";
    FString JoinedSourceLanguage;

    /** True when the texts and the files have to be put together again */
    bool bJoinWanted = true;

    /** True when translations have to go along with their texts again, though the texts are the same */
    bool bMoveWanted = false;

    /** What is put together now, or null; the search and the files stay as they are meanwhile */
    TUniquePtr<FTranslationJoin> Join;

    /** What is saved now, or null */
    TUniquePtr<FTranslationSave> Save;

    /** The job of Join or Save; only one of them runs */
    FJobHandle Job;

    /** How often the texts and the files were put together */
    uint64 JoinCount = 0;

    /** The steps to take back and to make again, the latest last */
    TArray<FTranslationStep> Done;
    TArray<FTranslationStep> Undone;

    /** True while a change of the same text goes on with the last step */
    bool bStepOpen = false;

    /** What people have to know */
    TArray<FString> Messages;
};
