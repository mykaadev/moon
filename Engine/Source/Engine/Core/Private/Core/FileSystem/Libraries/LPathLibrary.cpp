#include "Core/FileSystem/Libraries/LPathLibrary.h"

#include "Core/FileSystem/Libraries/LStdPathConversionLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"

#include <system_error>

FString LPathLibrary::Combine(FStringView Left, FStringView Right)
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

FString LPathLibrary::GetFileName(FStringView Path)
{
    const FString Generic = LStdPathConversionLibrary::FromStdPath(LStdPathConversionLibrary::ToStdPath(Path));
    const int32 Slash = Generic.View().FindLastChar('/');
    return Slash == IndexNone ? Generic : Generic.RightChop(Slash + 1);
}

FString LPathLibrary::GetBaseFileName(FStringView Path)
{
    const FString FileName = GetFileName(Path);
    const int32 Dot = FileName.View().FindLastChar('.');
    return Dot <= 0 ? FileName : FileName.Left(Dot);
}

FString LPathLibrary::GetExtension(FStringView Path)
{
    const FString FileName = GetFileName(Path);
    const int32 Dot = FileName.View().FindLastChar('.');
    return Dot <= 0 ? FString() : FileName.RightChop(Dot + 1);
}

FString LPathLibrary::GetDottedExtension(FStringView Path)
{
    const FString Extension = GetExtension(Path);
    return Extension.IsEmpty() ? FString() : FString::Format(".{}", Extension);
}

FString LPathLibrary::GetDirectory(FStringView Path)
{
    const FString Generic = LStdPathConversionLibrary::FromStdPath(LStdPathConversionLibrary::ToStdPath(Path));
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

FString LPathLibrary::Normalize(FStringView Path)
{
    if (Path.IsEmpty())
    {
        return FString();
    }

    FString Result = LStdPathConversionLibrary::FromStdPath(LStdPathConversionLibrary::ToStdPath(Path).lexically_normal());
    while (Result.Len() > 1 && Result.EndsWith("/"))
    {
        Result = Result.LeftChop(1);
    }
    return Result;
}

bool LPathLibrary::IsSame(FStringView Left, FStringView Right)
{
    // Where capitals make two files, a check that is too careful costs less than one that misses
    return Normalize(Left).Equals(Normalize(Right), ECaseSensitivity::Insensitive);
}

bool LPathLibrary::IsInside(FStringView Path, FStringView Folder)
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

bool LPathLibrary::IsAbsolute(FStringView Path)
{
    if (Path.StartsWith("/") || Path.StartsWith("\\"))
    {
        return true;
    }
    return LStdPathConversionLibrary::ToStdPath(Path).is_absolute();
}

FString LPathLibrary::MakeAbsolute(FStringView Path)
{
    std::error_code Error;
    const std::filesystem::path Absolute = std::filesystem::absolute(LStdPathConversionLibrary::ToStdPath(Path), Error);
    if (Error)
    {
        return Normalize(Path);
    }
    return Normalize(LStdPathConversionLibrary::FromStdPath(Absolute));
}

FString LPathLibrary::ToDisplayPath(FStringView Path)
{
    // Windows keeps the home folder in USERPROFILE, other systems in HOME
    FString Home = LSystemLibrary::GetEnvironmentValue("HOME");
    if (Home.IsEmpty())
    {
        Home = LSystemLibrary::GetEnvironmentValue("USERPROFILE");
    }
    const FString Normalized = Normalize(Path);
    Home = Normalize(Home);
    if (Home.Len() <= 1 || !Normalized.StartsWith(FString::Format("{}/", Home)))
    {
        return Normalized;
    }
    return FString::Format("~{}", Normalized.View().RightChop(Home.Len()));
}
