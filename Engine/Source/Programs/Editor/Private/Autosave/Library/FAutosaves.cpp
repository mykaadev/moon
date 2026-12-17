#include "Autosave/Library/FAutosaves.h"

#include "Application/MApplication.h"
#include "Documents/MEditorDocument.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "MEditor.h"
#include "Misc/Library/FSystem.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"
#include "Restart/Library/FEditorSessions.h"
#include "SceneEditing/MSceneDocument.h"
#include "Settings/MSettings.h"
#include "Transactions/MTransactions.h"

// The log category of the safety copies
static constexpr FLogCategory LogAutosave = FLogCategory("Autosave");

// One choice of the interval setting
struct FAutosaveInterval final
{
    /** The value of the setting */
    FStringView Name;

    /** The seconds between copies */
    double Seconds;
};

// The choices of the interval setting
static constexpr FAutosaveInterval AutosaveIntervals[] = {{"Off", 0.0}, {"1 min", 60.0}, {"2 min", 120.0}, {"5 min", 300.0}};

void FAutosaves::Start(FAutosaveData& Data, MEditor& Editor)
{
    MSettings& Settings = Editor.GetApplication().GetSubsystem<MSettings>();
    FSettingDesc Interval;
    Interval.Name = FString(IntervalName);
    Interval.Description = "How often unsaved work is copied to the project's Saved folder; always before Play";
    Interval.Section = "Editor";
    Interval.bPreference = true;
    for (const FAutosaveInterval& Choice : AutosaveIntervals)
    {
        Interval.Options.Add(FString(Choice.Name));
    }
    Data.Interval = Settings.Register<FString>(MoveTemp(Interval), FString("2 min"));
    Data.bWorks = !Settings.GetFile(ESettingLayer::User).IsEmpty() && !Editor.GetApplication().GetCommandLine().GetValue("RunFile").IsSet();
}

void FAutosaves::Stop(FAutosaveData& Data, MEditor& Editor)
{
    Editor.GetApplication().GetSubsystem<MSettings>().Unregister(IntervalName);

    // The editor closes in order, so nothing is lost; a copy still asked about stays
    if (Data.Lock.IsValid() && !Data.Found.IsSet())
    {
        RemoveFile(Data, Editor);
    }
    Editor.GetApplication().GetSubsystem<MJobSystem>().Wait(Data.WriteJob);
    Data.Lock.Reset();
}

void FAutosaves::Update(FAutosaveData& Data, MEditor& Editor)
{
    if (!Data.bWorks || Data.Found.IsSet() || (!Data.Lock.IsValid() && !TakeLock(Data, Editor)))
    {
        return;
    }
    const uint64 Now = FSystem::GetMonotonicNanoseconds();
    const uint64 State = GetState(Editor);
    if (State != Data.Seen)
    {
        Data.Seen = State;
        Data.ChangedAt = Now;
    }
    if (State == Data.Copied)
    {
        return;
    }
    if (CountUnsaved(Editor) == 0)
    {
        RemoveFile(Data, Editor);
        Data.Copied = State;
        Data.WaitingSince = 0;
        return;
    }

    // A copy waits for its time, then for a moment in which nothing changes
    Data.WaitingSince = Data.WaitingSince == 0 ? Now : Data.WaitingSince;
    const double Interval = GetInterval(Data);
    if (Interval > 0.0 && FSystem::GetSecondsSince(Data.WaitingSince) >= Interval && FSystem::GetSecondsSince(Data.ChangedAt) >= RestSeconds
        && !Editor.IsPlaying() && !Editor.GetTransactions().IsOpen() && MJobSystem::IsDone(Data.WriteJob))
    {
        (void)Copy(Data, Editor);
    }
}

void FAutosaves::CopyBefore(FAutosaveData& Data, MEditor& Editor)
{
    if (Data.Lock.IsValid() && !Data.Found.IsSet() && GetInterval(Data) > 0.0 && GetState(Editor) != Data.Copied)
    {
        (void)Copy(Data, Editor);
    }
}

int32 FAutosaves::Copy(FAutosaveData& Data, MEditor& Editor)
{
    FAutosave Autosave;
    Autosave.Session = FEditorSessions::Capture(Editor);
    for (const MEditorDocument* const Document : Editor.GetDocuments())
    {
        if (Document->GetFile().GetUnsavedCount() > 0)
        {
            Autosave.Documents.Add(Document->GetFile().WriteBackup());
        }
    }
    Data.Copied = GetState(Editor);
    Data.WaitingSince = 0;
    if (Autosave.Documents.IsEmpty())
    {
        RemoveFile(Data, Editor);
        return 0;
    }

    // A worker writes the file, so the frame does not wait for the disk
    MJobSystem& Jobs = Editor.GetApplication().GetSubsystem<MJobSystem>();
    Jobs.Wait(Data.WriteJob);
    const FString Text = FPropertyText::WriteDocument(FReflection::GetStruct<FAutosave>(), &Autosave, "Autosave");
    Data.bHasFile = true;
    Data.WriteJob = Jobs.Start(1, 1, [Text, File = GetFile(Data, Editor)](int32, int32, int32)
    {
        const TResult<void> Folder = FFileSystem::CreateDirectories(FPath::GetDirectory(File));
        const TResult<void> Written = Folder.IsOk() ? FFileSystem::WriteTextFile(File, Text) : Folder;
        if (Written.IsError())
        {
            FLog::Warning(LogAutosave, "The unsaved work cannot be copied: {}", Written.GetError().Message);
        }
    });
    return Autosave.Documents.Num();
}

TResult<bool> FAutosaves::Find(FAutosaveData& Data, MEditor& Editor)
{
    if (Data.bAskLater)
    {
        Data.bAskLater = false;
        return true;
    }
    Editor.GetApplication().GetSubsystem<MJobSystem>().Wait(Data.WriteJob);
    const FString File = GetFile(Data, Editor);
    if (!FFileSystem::IsFile(File))
    {
        return false;
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(File);
    ENGINE_RETURN_IF_ERROR(Text);
    FAutosave Found;
    ENGINE_RETURN_IF_ERROR(FPropertyText::ReadDocument(FReflection::GetStruct<FAutosave>(), &Found, *Text, "Autosave"));
    if (Found.Documents.IsEmpty())
    {
        return false;
    }

    // The time of day, with the date when it was not today
    const int64 Now = FSystem::GetUnixSeconds();
    const FLocalTime Today = FSystem::ToLocalTime(Now);
    const FLocalTime Kept = FSystem::ToLocalTime(Now - static_cast<int64>(FFileSystem::GetSecondsSinceChange(File).Get(0.0)));
    const FString Time = FString::Format("{:02}:{:02}", Kept.Hour, Kept.Minute);
    Data.FoundAt = Kept.DayNumber == Today.DayNumber ? Time : FString::Format("{:04}-{:02}-{:02} {}", Kept.Year, Kept.Month, Kept.Day, Time);
    Data.Found = MoveTemp(Found);
    return true;
}

bool FAutosaves::CanFind(const FAutosaveData& Data, MEditor& Editor)
{
    if (Data.bAskLater)
    {
        return !Editor.IsPlaying();
    }
    return !Data.Found.IsSet() && !Editor.IsPlaying() && CountUnsaved(Editor) == 0 && (Data.bHasFile || FFileSystem::IsFile(GetFile(Data, Editor)));
}

TResult<void> FAutosaves::Restore(FAutosaveData& Data, MEditor& Editor)
{
    if (!Data.Found.IsSet())
    {
        return MakeError("There is no unsaved work to restore.");
    }
    const FAutosave Found = MoveTemp(Data.Found.GetValue());
    Data.Found.Reset();
    FEditorSessions::Open(Editor, Found.Session);
    FString Problems;
    for (const FSceneBackup& Backup : Found.Documents)
    {
        if (const TResult<void> Restored = RestoreDocument(Editor, Backup); Restored.IsError())
        {
            Problems.Append(FString::Format("{}{}", Problems.IsEmpty() ? "" : " ", Restored.GetError().Message));
        }
    }
    FEditorSessions::Show(Editor, Found.Session);

    // What cannot be put back is never thrown away
    const FString File = GetFile(Data, Editor);
    const FString Aside = FPath::Combine(FPath::GetDirectory(File), "AutosaveNotRestored.toml");
    if (!Problems.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(FFileSystem::CopyFile(File, Aside));
    }
    if (Data.bWorks)
    {
        (void)Copy(Data, Editor);
    }
    else
    {
        RemoveFile(Data, Editor);
    }
    if (!Problems.IsEmpty())
    {
        return MakeError("{} That work is in {}.", Problems, Aside);
    }
    return {};
}

void FAutosaves::Discard(FAutosaveData& Data, MEditor& Editor)
{
    Data.Found.Reset();
    Data.bHasFile = true;
    RemoveFile(Data, Editor);
}

TResult<void> FAutosaves::RestoreDocument(MEditor& Editor, const FSceneBackup& Backup)
{
    if (!Backup.Asset.IsValid())
    {
        // A scene that never had a file
        Editor.GetSceneDocument().New();
        return Editor.GetSceneDocument().RestoreBackup(Backup);
    }
    for (const MEditorDocument* const Document : Editor.GetDocuments())
    {
        if (Document->GetFile().GetAssetId() == Backup.Asset)
        {
            return Document->GetFile().RestoreBackup(Backup);
        }
    }
    return MakeError("{} cannot be opened.", Backup.Name);
}

void FAutosaves::RemoveFile(FAutosaveData& Data, MEditor& Editor)
{
    if (!Data.bHasFile)
    {
        return;
    }
    Editor.GetApplication().GetSubsystem<MJobSystem>().Wait(Data.WriteJob);
    if (const TResult<void> Deleted = FFileSystem::DeleteFile(GetFile(Data, Editor)); Deleted.IsError())
    {
        FLog::Warning(LogAutosave, "{}", Deleted.GetError().Message);
    }
    Data.bHasFile = false;
}

bool FAutosaves::TakeLock(FAutosaveData& Data, MEditor& Editor)
{
    const uint64 Now = FSystem::GetMonotonicNanoseconds();
    if (Now < Data.NextLockTry)
    {
        return false;
    }
    static constexpr uint64 TwoSeconds = 2'000'000'000;
    Data.NextLockTry = Now + TwoSeconds;
    const FString Folder = FPath::GetDirectory(GetFile(Data, Editor));
    if (FFileSystem::CreateDirectories(Folder).IsError())
    {
        return false;
    }
    TResult<TUniquePtr<MFileLock>> Lock = MFileLock::Create(FPath::Combine(Folder, "Editor.lock"));
    if (Lock.IsError())
    {
        return false;
    }
    Data.Lock = Lock.StealValue();
    Data.Copied = GetState(Editor);
    Data.Seen = Data.Copied;

    // A file here means that the editor before this one did not close in order
    const TResult<bool> Found = Find(Data, Editor);
    if (Found.IsError())
    {
        FLog::Warning(LogAutosave, "The work that was kept cannot be read: {}", Found.GetError().Message);
    }
    return Found.IsOk() && !*Found;
}

uint64 FAutosaves::GetState(MEditor& Editor)
{
    uint64 State = 0;
    for (const MEditorDocument* const Document : Editor.GetDocuments())
    {
        for (const uint64 Part : {Document->GetTransactions().GetChangeCount(), Document->GetFile().GetOpenCount(), static_cast<uint64>(Document->GetFile().GetUnsavedCount())})
        {
            State = State * 1'000'003 + Part + 1;
        }
    }
    return State;
}

int32 FAutosaves::CountUnsaved(MEditor& Editor)
{
    int32 Count = 0;
    for (const MEditorDocument* const Document : Editor.GetDocuments())
    {
        Count += Document->GetFile().GetUnsavedCount() > 0 ? 1 : 0;
    }
    return Count;
}

double FAutosaves::GetInterval(const FAutosaveData& Data)
{
    for (const FAutosaveInterval& Choice : AutosaveIntervals)
    {
        if (Choice.Name.Equals(Data.Interval.Get(), ECaseSensitivity::Insensitive))
        {
            return Choice.Seconds;
        }
    }
    return 0.0;
}

FString FAutosaves::GetFile(const FAutosaveData& Data, MEditor& Editor)
{
    const FString Folder = FPath::Combine(FPath::GetDirectory(Editor.GetProjectFile()), "Saved");
    return FPath::Combine(Folder, Data.bWorks ? FStringView("Autosave.toml") : FStringView("AutosaveScript.toml"));
}
