#include "Platform/Objects/MLocalPipe.h"

#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Strings/Libraries/LWideTextLibrary.h"

#if defined(_WIN32)
    #include <windows.h>

    #include <aclapi.h>
    #include <sddl.h>

/** The bytes that Windows keeps for each direction */
static constexpr DWORD PipeBuffer = 64 * 1024;

/** The name of a pipe as Windows wants it */
static std::wstring GetPipePath(FStringView Name)
{
    return LWideTextLibrary::FromUtf8(FString::Format("\\\\.\\pipe\\{}", Name));
}
#endif

MLocalPipe::MLocalPipe(void* InHandle, bool bInListens)
    : Handle(InHandle)
    , bListens(bInListens)
    , bConnected(!bInListens)
{
}

FString MLocalPipe::MakeName(FStringView Purpose, FStringView Folder)
{
    // Windows does not tell capital letters in a path from small ones
    const FString Path = LPathLibrary::Normalize(LPathLibrary::MakeAbsolute(Folder)).ToLower();
    const uint64 Hash = LHashLibrary::Bytes(0, TArrayView<const uint8>(reinterpret_cast<const uint8*>(Path.GetCStr()), Path.Len()));
    return FString::Format("moon-{}-{:016x}", Purpose, Hash);
}

FString MLocalPipe::GetUser()
{
#if defined(_WIN32)
    HANDLE Token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &Token))
    {
        return FString();
    }
    alignas(TOKEN_USER) uint8 Buffer[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    DWORD Size = 0;
    LPWSTR Text = nullptr;
    FString User;
    if (GetTokenInformation(Token, TokenUser, Buffer, sizeof(Buffer), &Size)
        && ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(Buffer)->User.Sid, &Text))
    {
        User = LWideTextLibrary::ToUtf8(Text);
        LocalFree(Text);
    }
    CloseHandle(Token);
    return User;
#else
    return FString();
#endif
}

TResult<TUniquePtr<MLocalPipe>> MLocalPipe::Listen([[maybe_unused]] FStringView Name)
{
#if defined(_WIN32)
    // Only the person who runs this program can open it, and not from another computer
    const FString User = GetUser();
    PSECURITY_DESCRIPTOR Security = nullptr;
    if (User.IsEmpty()
        || !ConvertStringSecurityDescriptorToSecurityDescriptorW(LWideTextLibrary::FromUtf8(FString::Format("O:{}D:P(A;;GA;;;{})", User, User)).c_str(),
            SDDL_REVISION_1, &Security, nullptr))
    {
        return MakeError("Windows does not tell who runs this program.");
    }
    SECURITY_ATTRIBUTES Attributes = {sizeof(SECURITY_ATTRIBUTES), Security, FALSE};
    const HANDLE Opened = CreateNamedPipeW(GetPipePath(Name).c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_NOWAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, PipeBuffer, PipeBuffer, 0, &Attributes);
    LocalFree(Security);
    if (Opened == INVALID_HANDLE_VALUE)
    {
        return MakeError("Another program already listens at '{}'.", Name);
    }
    return TUniquePtr<MLocalPipe>(new MLocalPipe(Opened, true));
#else
    return MakeError("Local pipes work only on Windows.");
#endif
}

TResult<TUniquePtr<MLocalPipe>> MLocalPipe::Connect([[maybe_unused]] FStringView Name)
{
#if defined(_WIN32)
    // The other program may ask who this is, but it cannot act in this person's name
    const HANDLE Opened = CreateFileW(GetPipePath(Name).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
        SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
    if (Opened == INVALID_HANDLE_VALUE)
    {
        return GetLastError() == ERROR_FILE_NOT_FOUND ? MakeError("No program listens at '{}'.", Name)
                                                      : MakeError("The program that listens at '{}' is busy.", Name);
    }
    TUniquePtr<MLocalPipe> Pipe(new MLocalPipe(Opened, false));

    // Somebody else could have taken the name first, to read what is sent
    PSID Owner = nullptr;
    PSECURITY_DESCRIPTOR Security = nullptr;
    LPWSTR Text = nullptr;
    FString Other;
    if (GetSecurityInfo(Opened, SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION, &Owner, nullptr, nullptr, nullptr, &Security) == ERROR_SUCCESS)
    {
        if (ConvertSidToStringSidW(Owner, &Text))
        {
            Other = LWideTextLibrary::ToUtf8(Text);
            LocalFree(Text);
        }
        LocalFree(Security);
    }
    if (Other.IsEmpty() || Other != GetUser())
    {
        return MakeError("Another person's program listens at '{}'.", Name);
    }
    DWORD Mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
    if (!SetNamedPipeHandleState(Opened, &Mode, nullptr, nullptr))
    {
        return MakeError("The connection to '{}' ended at once.", Name);
    }
    return Pipe;
#else
    return MakeError("Local pipes work only on Windows.");
#endif
}

bool MLocalPipe::Exists([[maybe_unused]] FStringView Name)
{
#if defined(_WIN32)
    return WaitNamedPipeW(GetPipePath(Name).c_str(), 1) || GetLastError() != ERROR_FILE_NOT_FOUND;
#else
    return false;
#endif
}

MLocalPipe::~MLocalPipe()
{
#if defined(_WIN32)
    CloseHandle(Handle);
#endif
}

bool MLocalPipe::Update()
{
#if defined(_WIN32)
    if (!bConnected && bListens)
    {
        bConnected = ConnectNamedPipe(Handle, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED;

        // One that came and left before this look has to be let go first
        if (!bConnected && GetLastError() == ERROR_NO_DATA)
        {
            Disconnect();
        }
    }
    if (bConnected && (!Send() || !Receive()))
    {
        Disconnect();
    }
#endif
    return bConnected;
}

bool MLocalPipe::Send()
{
#if defined(_WIN32)
    int32 Sent = 0;
    while (Sent < Outgoing.Len())
    {
        DWORD Written = 0;
        const DWORD Size = static_cast<DWORD>(LMathLibrary::Min(Outgoing.Len() - Sent, static_cast<int32>(PipeBuffer)));
        if (!WriteFile(Handle, Outgoing.View().GetData() + Sent, Size, &Written, nullptr))
        {
            return false;
        }
        if (Written == 0)
        {
            break;
        }
        Sent += static_cast<int32>(Written);
    }
    Outgoing = FString(Outgoing.View().Mid(Sent));
#endif
    return true;
}

bool MLocalPipe::Receive()
{
#if defined(_WIN32)
    while (true)
    {
        DWORD Available = 0;
        if (!PeekNamedPipe(Handle, nullptr, 0, nullptr, &Available, nullptr))
        {
            // The last lines of one that closed can still be read
            return Incoming.Contains("\n");
        }
        if (Available == 0)
        {
            return true;
        }
        char Buffer[4096];
        DWORD Read = 0;
        if (!ReadFile(Handle, Buffer, LMathLibrary::Min(Available, static_cast<DWORD>(sizeof(Buffer))), &Read, nullptr))
        {
            return Incoming.Contains("\n");
        }
        Incoming.Append(FStringView(Buffer, static_cast<int32>(Read)));
        if (Incoming.Len() > MaxLine)
        {
            return false;
        }
    }
#else
    return true;
#endif
}

TOptional<FString> MLocalPipe::ReadLine()
{
    const int32 End = Incoming.View().Find("\n");
    if (End == IndexNone)
    {
        return {};
    }
    const FString Line(Incoming.View().Left(End));
    Incoming = FString(Incoming.View().Mid(End + 1));
    return Line;
}

void MLocalPipe::WriteLine(FStringView Line)
{
    Outgoing.Append(Line);
    Outgoing.AppendChar('\n');
}

void MLocalPipe::Disconnect()
{
#if defined(_WIN32)
    if (bListens)
    {
        // Listens again at once, so that the next program does not find it closed
        DisconnectNamedPipe(Handle);
        (void)ConnectNamedPipe(Handle, nullptr);
    }
#endif
    bConnected = false;
    Incoming = FString();
    Outgoing = FString();
}
