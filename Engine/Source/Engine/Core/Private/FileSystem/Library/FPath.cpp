#include "FileSystem/Library/FPath.h"

#include "FileSystem/Library/FStdPathConversion.h"
#include "Misc/Library/FSystem.h"

#include <system_error>

FString FPath::Combine(FStringView Left, FStringView Right)
{
    if (Left.IsEmpty() || IsAbsolute(Right))
    {
        return FString(Right);
    }
    if (Right.IsEmpty())
    {
        return FString(Left);
    }

    FString Result(Left);
    if (!Result.EndsWith("/") && !Result.EndsWith("\\"))
    {
        Result.AppendChar('/');
    }
    Result.Append(Right);
    return Result;
}

FString FPath::GetFileName(FStringView Path)
{
    const FString Generic = FStdPathConversion::FromStdPath(FStdPathConversion::ToStdPath(Path));
    const int32 Slash = Generic.View().FindLastChar('/');
    return Slash == IndexNone ? Generic : Generic.RightChop(Slash + 1);
}

FString FPath::GetBaseFileName(FStringView Path)
{
    const FString FileName = GetFileName(Path);
    const int32 Dot = FileName.View().FindLastChar('.');
    return Dot <= 0 ? FileName : FileName.Left(Dot);
}

FString FPath::GetExtension(FStringView Path)
{
    const FString FileName = GetFileName(Path);
    const int32 Dot = FileName.View().FindLastChar('.');
    return Dot <= 0 ? FString() : FileName.RightChop(Dot + 1);
}

FString FPath::GetDottedExtension(FStringView Path)
{
    const FString Extension = GetExtension(Path);
    return Extension.IsEmpty() ? FString() : FString::Format(".{}", Extension);
}

FString FPath::GetDirectory(FStringView Path)
{
    const FString Generic = FStdPathConversion::FromStdPath(FStdPathConversion::ToStdPath(Path));
    const int32 Slash = Generic.View().FindLastChar('/');
    if (Slash == IndexNone)
    {
        return FString();
    }
    if (Slash == 0)
    {
        return FString("/");
    }
    return Generic.Left(Slash);
}

FString FPath::Normalize(FStringView Path)
{
    if (Path.IsEmpty())
    {
        return FString();
    }

    FString Result = FStdPathConversion::FromStdPath(FStdPathConversion::ToStdPath(Path).lexically_normal());
    while (Result.Len() > 1 && Result.EndsWith("/"))
    {
        Result = Result.LeftChop(1);
    }
    return Result;
}

bool FPath::IsSame(FStringView Left, FStringView Right)
{
    // Where capitals make two files, a check that is too careful costs less than one that misses
    return Normalize(Left).Equals(Normalize(Right), ECaseSensitivity::Insensitive);
}

bool FPath::IsInside(FStringView Path, FStringView Folder)
{
    if (Folder.IsEmpty())
    {
        return false;
    }

    // The '/' keeps Ships2 out of Ships; only the root ends with it already
    FString Start = Normalize(Folder);
    if (!Start.EndsWith("/"))
    {
        Start.AppendChar('/');
    }
    return FString::Format("{}/", Normalize(Path)).StartsWith(Start, ECaseSensitivity::Insensitive);
}

bool FPath::IsAbsolute(FStringView Path)
{
    if (Path.StartsWith("/") || Path.StartsWith("\\"))
    {
        return true;
    }
    return FStdPathConversion::ToStdPath(Path).is_absolute();
}

FString FPath::MakeAbsolute(FStringView Path)
{
    std::error_code Error;
    const std::filesystem::path Absolute = std::filesystem::absolute(FStdPathConversion::ToStdPath(Path), Error);
    if (Error)
    {
        return Normalize(Path);
    }
    return Normalize(FStdPathConversion::FromStdPath(Absolute));
}

FString FPath::ToDisplayPath(FStringView Path)
{
    // Windows keeps the home folder in USERPROFILE, other systems in HOME
    FString Home = FSystem::GetEnvironmentValue("HOME");
    if (Home.IsEmpty())
    {
        Home = FSystem::GetEnvironmentValue("USERPROFILE");
    }
    const FString Normalized = Normalize(Path);
    Home = Normalize(Home);
    if (Home.Len() <= 1 || !Normalized.StartsWith(FString::Format("{}/", Home)))
    {
        return Normalized;
    }
    return FString::Format("~{}", Normalized.View().RightChop(Home.Len()));
}
