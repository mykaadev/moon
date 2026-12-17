#include "Platform/MFileDialog.h"

#include "Platform/MWindow.h"

#include <SDL3/SDL.h>

void MFileDialog::OpenFile(const MWindow& Window, FStringView InFilterName, FStringView InFilterPattern, FStringView InDefaultLocation)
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

    const SDL_DialogFileFilter Filter = SDL_DialogFileFilter(FilterName.GetCStr(), FilterPattern.GetCStr());
    SDL_ShowOpenFileDialog(&MFileDialog::OnDialogClosed, this, Window.GetPlatformHandle(), &Filter, 1,
        DefaultLocation.IsEmpty() ? nullptr : DefaultLocation.GetCStr(), false);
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
    const MScopeLock Lock(Mutex);
    TOptional<FString> Taken = Result;
    Result.Reset();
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
        else if (FileList[0] != nullptr)
        {
            Dialog.Result = FString(FileList[0]);
        }
    }
    Dialog.bOpen = false;
}
