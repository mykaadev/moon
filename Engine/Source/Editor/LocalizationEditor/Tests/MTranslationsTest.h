#pragma once

#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "CoreMinimal.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "Localization/FLocalizationAssetTypes.h"
#include "Misc/Library/FSystem.h"
#include "Translations/MTranslations.h"

#include <doctest/doctest.h>

// A project on disk whose texts are in one code file, and its translations
class MTranslationsTest final
{
public: // Functions
    /** A project with Code in its only code file and Workers worker threads */
    explicit MTranslationsTest(FStringView Code, int32 Workers = 2)
        : Jobs(Workers)
    {
        FLocalizationAssetTypes::Register(Types);
        REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Content, "Languages")).IsOk());
        WriteCode(Code);
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content, Types);
        REQUIRE(Created.IsOk());
        Assets = Created.StealValue();
    }

    ~MTranslationsTest()
    {
        Translations.Reset();
        Assets.Reset();
        (void)FFileSystem::DeleteDirectoryRecursively(Directory);
    }

    MTranslationsTest(const MTranslationsTest&) = delete;
    MTranslationsTest& operator=(const MTranslationsTest&) = delete;

    /** Opens the translations, closed first when they are open, and finds everything */
    MTranslations& Open()
    {
        Close();
        Assets->WatchFiles();
        Translations = MakeUnique<MTranslations>(*Assets, Components, Jobs);
        Translations->Finish();
        return *Translations;
    }

    /** Closes the translations, as the editor does */
    void Close() { Translations.Reset(); }

    /** Writes the code file */
    void WriteCode(FStringView Code)
    {
        const FString File = FPath::Combine(Directory, "Source/Game.cpp");
        REQUIRE(FFileSystem::CreateDirectories(FPath::GetDirectory(File)).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(File, Code).IsOk());
    }

    /** Writes the language file Name before anything is open */
    void Add(FStringView Name, FStringView Data)
    {
        REQUIRE(FAssetFile::Create(GetPath(Name), "Language", Data).IsOk());
        REQUIRE(Assets->Rescan().IsOk());
        Assets->PollChanges();
    }

    /** Writes Data into the language file Name as another program does, and waits until the project knows it */
    void Write(FStringView Name, FStringView Data)
    {
        const uint64 Count = Assets->GetChangeCount();
        REQUIRE(FAssetFile::SaveData(GetPath(Name), Data).IsOk());
        for (int32 Try = 0; Try < 500 && Assets->GetChangeCount() == Count; ++Try)
        {
            FSystem::Sleep(0.01);
            Assets->PollChanges();
        }
        REQUIRE(Assets->GetChangeCount() > Count);
    }

    /** Runs Seconds of frames of a tenth of a second, and lets the worker threads get done in each */
    void Run(float Seconds)
    {
        for (float Time = 0.0f; Time < Seconds; Time += 0.1f)
        {
            Assets->PollChanges();
            Translations->Update(0.1f);
            FSystem::Sleep(0.005);
        }
    }

    /** The data of the language file Name */
    [[nodiscard]] FString Read(FStringView Name) const
    {
        const TResult<FString> Data = FAssetFile::LoadText(GetPath(Name));
        return Data.IsOk() ? *Data : FString();
    }

    /** The path of the language file Name */
    [[nodiscard]] FString GetPath(FStringView Name) const { return FAssetFile::GetPath(FPath::Combine(Content, "Languages"), Name); }

    /** The translation of the text Id into the language Code; empty for none */
    [[nodiscard]] FString GetWords(FStringView Code, const FString& Id) const
    {
        const FTranslationFile* const File = Translations->Find(Code);
        const FLanguageText* const Entry = File != nullptr ? File->Find(Id) : nullptr;
        return Entry != nullptr ? Entry->Text : FString();
    }

public: // Variables
    /** The project's folder, and its content folder */
    FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonTranslationsTest-{}", FGuid::NewGuid()));
    FString Content = FPath::Combine(Directory, "Content");

    /** The types of assets and components */
    MAssetTypes Types;
    MComponentRegistry Components;

    /** The worker threads */
    MJobSystem Jobs;

    /** The assets */
    TUniquePtr<MAssetRegistry> Assets;

    /** The translations, once they are open */
    TUniquePtr<MTranslations> Translations;
};
