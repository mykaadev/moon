using System.Text.RegularExpressions;

namespace MoonBuild;

// Finds values that are made with braces, in the sources and in the guides. Braces are for lists only. One uses the
// constructor of a type, or a variable that is written to:
//
//     FColor Tint;
//     FVector2 Size = FVector2(1.0f, 1.0f);
//     FCommandDesc Save = FCommandDesc("file.save", "Save");
//     Save.Category = "File";
static partial class SourceCheck
{
    /** The lines that are wrong in the engine's folder and in the projects beside it */
    public static List<string> Run(string EngineFolder)
    {
        List<string> Wrong = [];
        foreach (string Folder in new[] { "Source", "Templates", "Docs/Technical", "../Projects" })
        {
            foreach (string Name in Files.Find(Files.Full(EngineFolder, Folder), ".h", ".cpp", ".md").Where(Each => !Skipped().IsMatch(Each)))
            {
                CheckFile(Name, Wrong);
            }
        }
        return Wrong;
    }

    static void CheckFile(string Name, List<string> Wrong)
    {
        HashSet<string> Structs = [];
        int Number = 0;
        foreach (string Line in File.ReadLines(Name))
        {
            ++Number;

            // Text in quotes may hold braces, and the templates write {{ProjectName}} in names
            string Code = Quoted().Replace(Line.Replace("{{ProjectName}}", "Name"), "");
            if (Named().IsMatch(Code) || Variable().IsMatch(Code) || Temporary().IsMatch(Code) || Unnamed().IsMatch(Code))
            {
                Wrong.Add($"{Name}:{Number}: {Line.Trim()}");
            }

            // The build sets local variables to zero, but not one that the function returns by name, so a C struct of a library
            // that is returned gets its value where it is declared: VkImageMemoryBarrier2 Barrier = VkImageMemoryBarrier2();
            if (Struct().Match(Line) is { Success: true } Found)
            {
                Structs.Add(Found.Groups[1].Value);
            }
            else if (Return().Match(Line) is { Success: true } Given && Structs.Contains(Given.Groups[1].Value))
            {
                Wrong.Add($"{Name}:{Number}: {Given.Groups[1].Value} is returned and not set to zero");
            }
            else if (Line.StartsWith('}'))
            {
                Structs.Clear();
            }
        }
    }

    [GeneratedRegex("/(Intermediate|Binaries|Saved|Generated|ThirdParty)/")]
    private static partial Regex Skipped();

    [GeneratedRegex("\"[^\"]*\"")]
    private static partial Regex Quoted();

    /** A field named with a dot inside braces */
    [GeneratedRegex(@"[{,][ \t]*\.[A-Za-z_][A-Za-z0-9_.]*[ \t]*(=[^=]|=$|\{)|^[ \t]*\.[A-Za-z_][A-Za-z0-9_.]*[ \t]*(=[^=].*[^;]$|=$|\{)")]
    private static partial Regex Named();

    /** A variable with braces after its name */
    [GeneratedRegex(@"^[ \t/]*[A-Za-z_][A-Za-z0-9_:<>,* ]* [A-Za-z_][A-Za-z0-9_]*\{")]
    private static partial Regex Variable();

    /** A type with braces after it */
    [GeneratedRegex(@"(^|[^A-Za-z0-9_:<])F[A-Z][A-Za-z0-9_]*\{")]
    private static partial Regex Temporary();

    /** Braces without a type: two to four floats where one value goes, or anything given to a variable of an F type. A row of a table, after another row, is fine */
    [GeneratedRegex(@"(\breturn|\(|(?<!\}),|\.[A-Za-z_]+ =)[ \t]*\{-?[0-9.]+f(, -?[0-9.]+f){1,3}\}|^[ \t/]*(?:(?:static|const|constexpr) )*F[A-Z][A-Za-z0-9_:]* [A-Za-z_][A-Za-z0-9_]* = \{")]
    private static partial Regex Unnamed();

    [GeneratedRegex(@"^[ \t]+(?:Vk|Vma|b2|b3|SDL_|cgltf_)[A-Za-z0-9_]* ([A-Za-z_][A-Za-z0-9_]*);$")]
    private static partial Regex Struct();

    [GeneratedRegex(@"^[ \t]+return ([A-Za-z_][A-Za-z0-9_]*);$")]
    private static partial Regex Return();
}
