#include "Platform/Objects/MFileDialog.h"

#include "Platform/Objects/MWindow.h"

#include <SDL3/SDL.h>

MFileDialog::MFileDialog() = default;

MFileDialog::~MFileDialog() = default;

void MFileDialog::OpenFile(const MWindow& Window, FStringView InFilterName, FStringView InFilterPattern, FStringView InDefaultLocation)
{
    ShowFiles(Window, InFilterName, InFilterPattern, InDefaultLocation, false);
}

void MFileDialog::OpenFiles(const MWindow& Window, FStringView InFilterName, FStringView InFilterPattern)
{
    ShowFiles(Window, InFilterName, InFilterPattern, {}, true);
}

void MFileDialog::ShowFiles(const MWindow& Window, FStringView InFilterName, FStringView InFilterPattern,
    FStringView InDefaultLocation, bool bMany)
{
    if (bOpen)
    {
        return;
    }
    bOpen = true;

    // The platform reads these after this call returns, so they are kept as members
    FilterName = FString(InFilterName);
    FilterPattern = FString(InFilterPattern);
    DefaultLocation = FString(InDefaultLocation);

    Filter = MakeUnique<SDL_DialogFileFilter>(FilterName.GetCStr(), FilterPattern.GetCStr());
    SDL_ShowOpenFileDialog(&MFileDialog::OnDialogClosed, this, Window.GetPlatformHandle(), Filter.Get(), 1,
        DefaultLocation.IsEmpty() ? nullptr : DefaultLocation.GetCStr(), bMany);
}

void MFileDialog::OpenFolder(const MWindow& Window, FStringView InDefaultLocation)
{
    if (bOpen)
    {
        return;
    }
    bOpen = true;

    DefaultLocation = FString(InDefaultLocation);
    SDL_ShowOpenFolderDialog(&MFileDialog::OnDialogClosed, this, Window.GetPlatformHandle(),
        DefaultLocation.IsEmpty() ? nullptr : DefaultLocation.GetCStr(), false);
}

TOptional<FString> MFileDialog::TakeResult()
{
    const TArray<FString> Taken = TakeResults();
    return Taken.IsEmpty() ? TOptional<FString>() : TOptional<FString>(Taken[0]);
}

TArray<FString> MFileDialog::TakeResults()
{
    const MScopeLock Lock(Mutex);
    TArray<FString> Taken = MoveTemp(Results);
    Results.Clear();
    return Taken;
}

TOptional<FString> MFileDialog::TakeError()
{
    const MScopeLock Lock(Mutex);
    TOptional<FString> Taken = Error;
    Error.Reset();
    return Taken;
}

void MFileDialog::OnDialogClosed(void* UserData, const char* const* FileList, int /*Filter*/)
{
    MFileDialog& Dialog = *static_cast<MFileDialog*>(UserData);
    {
        const MScopeLock Lock(Dialog.Mutex);
        if (FileList == nullptr)
        {
            Dialog.Error = FString::Format("Cannot open the file dialog: {}.", SDL_GetError());
        }
        for (const char* const* File = FileList; File != nullptr && *File != nullptr; ++File)
        {
            Dialog.Results.Add(FString(*File));
        }
    }
    Dialog.bOpen = false;
}
