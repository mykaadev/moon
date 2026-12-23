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
#include "UI/Widgets/SUI.h"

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

// A copy that an earlier editor left
struct FKeptAutosave final
{
    /** Its file */
    FString File;

    /** How many seconds ago it was written */
    double Age;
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

    // The editor closes in order, so nothing is lost; what an earlier one left is in files of its own and stays
    if (Data.Lock.IsValid())
    {
        RemoveFile(Data, Editor);
    }
    Editor.GetApplication().GetSubsystem<MJobSystem>().Wait(Data.WriteJob);
    Data.Lock.Reset();
}

void FAutosaves::Update(FAutosaveData& Data, MEditor& Editor)
{
    if (!Data.bWorks || (!Data.Lock.IsValid() && !TakeLock(Data, Editor)))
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
    if (Data.Lock.IsValid() && GetInterval(Data) > 0.0 && GetState(Editor) != Data.Copied)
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

bool FAutosaves::CanCopy(const FAutosaveData& Data, MEditor& Editor)
{
    return (!Data.bWorks || Data.Lock.IsValid()) && !Editor.IsPlaying();
}

TResult<bool> FAutosaves::Find(FAutosaveData& Data, MEditor& Editor)
{
    ENGINE_RETURN_IF_ERROR(SetAside(Data, Editor));
    const FString Folder = GetKeptFolder(Data, Editor);
    if (!FFileSystem::IsDirectory(Folder))
    {
        return false;
    }
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Folder);
    ENGINE_RETURN_IF_ERROR(Files);
    TArray<FKeptAutosave> Copies;
    for (const FString& File : *Files)
    {
        FKeptAutosave Copy;
        Copy.File = File;
        Copy.Age = FFileSystem::GetSecondsSinceChange(File).Get(0.0);
        Copies.Add(MoveTemp(Copy));
    }
    Copies.StableSort([](const FKeptAutosave& Left, const FKeptAutosave& Right)
    {
        return Left.Age < Right.Age;
    });

    // The newest first. One that cannot be read does not hide the work in the others
    TResult<bool> Result = false;
    for (const FKeptAutosave& Copy : Copies)
    {
        const TResult<void> Read = ReadKept(Data, Copy.File);
        if (Read.IsOk())
        {
            return true;
        }
        if (Result.IsOk())
        {
            Result = Read.GetError();
        }
    }
    return Result;
}

TResult<void> FAutosaves::ReadKept(FAutosaveData& Data, const FString& File)
{
    const TResult<FString> Text = FFileSystem::ReadTextFile(File);
    ENGINE_RETURN_IF_ERROR(Text);
    FAutosave Found;
    if (const TResult<void> Read = FPropertyText::ReadDocument(FReflection::GetStruct<FAutosave>(), &Found, *Text, "Autosave"); Read.IsError())
    {
        return MakeError("'{}': {}", File, Read.GetError().Message);
    }
    if (Found.Documents.IsEmpty())
    {
        return MakeError("'{}' holds no unsaved work.", File);
    }

    // The time of day, with the date when it was not today
    const int64 Now = FSystem::GetUnixSeconds();
    const FLocalTime Today = FSystem::ToLocalTime(Now);
    const FLocalTime Kept = FSystem::ToLocalTime(Now - static_cast<int64>(FFileSystem::GetSecondsSinceChange(File).Get(0.0)));
    const FString Time = FString::Format("{:02}:{:02}", Kept.Hour, Kept.Minute);
    Data.FoundAt = Kept.DayNumber == Today.DayNumber ? Time : FString::Format("{:04}-{:02}-{:02} {}", Kept.Year, Kept.Month, Kept.Day, Time);
    Data.Found = MoveTemp(Found);
    Data.FoundFile = File;
    return {};
}

bool FAutosaves::CanFind(const FAutosaveData& Data, MEditor& Editor)
{
    return CanCopy(Data, Editor) && !Data.Found.IsSet() && CountUnsaved(Editor) == 0
        && (Data.bHasFile || FFileSystem::IsFile(GetFile(Data, Editor)) || HasKept(Data, Editor));
}

TResult<void> FAutosaves::Restore(FAutosaveData& Data, MEditor& Editor)
{
    if (!Data.Found.IsSet())
    {
        return MakeError("There is no unsaved work to restore.");
    }

    // The question may open while a value is typed or dragged, and that change is kept too
    if (CountUnsaved(Editor) > 0)
    {
        KeepForLater(Data);
        return MakeError("Save your work first, then run Restore Unsaved Work again: the older work is still kept.");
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
    const FString Aside = GetFreeFile(FPath::GetDirectory(File), "AutosaveNotRestored");
    if (!Problems.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(FFileSystem::CopyFile(Data.FoundFile, Aside));
    }

    // It is the unsaved work of this editor now, so it becomes its copy: on the disk at every moment
    Editor.GetApplication().GetSubsystem<MJobSystem>().Wait(Data.WriteJob);
    if (const TResult<void> Moved = FFileSystem::Replace(Data.FoundFile, File); Moved.IsError())
    {
        FLog::Warning(LogAutosave, "{}", Moved.GetError().Message);
    }
    else
    {
        Data.bHasFile = true;
    }
    if (!Data.bWorks)
    {
        RemoveFile(Data, Editor);
    }
    if (HasKept(Data, Editor))
    {
        NotifyKept();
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
    if (const TResult<void> Deleted = FFileSystem::DeleteFile(Data.FoundFile); Deleted.IsError())
    {
        FLog::Warning(LogAutosave, "{}", Deleted.GetError().Message);
        return;
    }

    // An older crash may have left work too
    if (CanFind(Data, Editor))
    {
        FindOrWarn(Data, Editor);
    }
}

void FAutosaves::KeepForLater(FAutosaveData& Data)
{
    Data.Found.Reset();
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

TResult<void> FAutosaves::SetAside(FAutosaveData& Data, MEditor& Editor)
{
    Editor.GetApplication().GetSubsystem<MJobSystem>().Wait(Data.WriteJob);
    const FString File = GetFile(Data, Editor);
    if (FFileSystem::IsFile(File))
    {
        const FString Folder = GetKeptFolder(Data, Editor);
        ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(Folder));
        ENGINE_RETURN_IF_ERROR(FFileSystem::Move(File, GetFreeFile(Folder, "Autosave")));
    }
    Data.bHasFile = false;
    return {};
}

bool FAutosaves::HasKept(const FAutosaveData& Data, MEditor& Editor)
{
    return !FFileSystem::IsDirectoryEmpty(GetKeptFolder(Data, Editor));
}

void FAutosaves::FindOrWarn(FAutosaveData& Data, MEditor& Editor)
{
    if (const TResult<bool> Found = Find(Data, Editor); Found.IsError())
    {
        FLog::Warning(LogAutosave, "The work that was kept cannot be read: {}", Found.GetError().Message);
    }
}

void FAutosaves::NotifyKept()
{
    SUI::Notify(EUINotify::Info, "Unsaved work of an earlier session is kept. Save this, then search or run Restore Unsaved Work in the top bar to see it.");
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

    // A file here means that the editor before this one did not close in order. No copy may go over it
    if (const TResult<void> Kept = SetAside(Data, Editor); Kept.IsError())
    {
        FLog::Warning(LogAutosave, "The work that was kept cannot be set aside: {}", Kept.GetError().Message);
        return false;
    }
    Data.Lock = Lock.StealValue();
    if (CanFind(Data, Editor))
    {
        FindOrWarn(Data, Editor);
    }
    else if (HasKept(Data, Editor))
    {
        NotifyKept();
    }
    return true;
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

FString FAutosaves::GetKeptFolder(const FAutosaveData& Data, MEditor& Editor)
{
    const FString Folder = FPath::Combine(FPath::GetDirectory(Editor.GetProjectFile()), "Saved");
    return FPath::Combine(Folder, Data.bWorks ? FStringView("AutosaveKept") : FStringView("AutosaveScriptKept"));
}

FString FAutosaves::GetFreeFile(FStringView Folder, FStringView Name)
{
    FString File = FPath::Combine(Folder, FString::Format("{}.toml", Name));
    for (int32 Number = 2; FFileSystem::Exists(File); ++Number)
    {
        File = FPath::Combine(Folder, FString::Format("{}{}.toml", Name, Number));
    }
    return File;
}
