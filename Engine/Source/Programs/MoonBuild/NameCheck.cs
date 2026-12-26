using System.Text.RegularExpressions;

namespace MoonBuild;

// Finds headers whose types do not have the letter, the ending and the folder of their kind
static partial class NameCheck
{
    /** A kind of type: its letter, its ending, and its folder */
    record Kind(char Letter, string Ending, string Folder);

    static readonly Kind[] Kinds =
    [
        new('C', "Component", "Components"),
        new('B', "Behavior", "Behaviors"),
        new('S', "Subsystem", "Subsystems"),
        new('A', "Asset", "Assets"),
        new('L', "Library", "Libraries"),
        new('W', "Widget", "Widgets"),
        new('I', "", "Interfaces"),
        new('M', "Tool", "Tools"),
        new('M', "Mode", "Modes"),
        new('M', "Registry", "Registries"),
        new('M', "", "Objects"),
        new('F', "", "Types"),
        new('E', "", "Types"),
        new('T', "", "Types"),
    ];

    /** The letters that stand for one kind alone, so a type that has one has its ending too */
    const string OneKind = "CBSALW";

    /** What is wrong in the engine's modules and in those of the projects beside it */
    public static List<string> Run(string EngineFolder)
    {
        List<string> Wrong = [];
        List<string> Modules = [.. Directory.GetDirectories($"{EngineFolder}/Source").SelectMany(Directory.GetDirectories)];
        string Projects = Files.Full(EngineFolder, "../Projects");
        if (Directory.Exists(Projects))
        {
            Modules.AddRange(Directory.GetDirectories(Projects).Where(SourceTree.HasCode).SelectMany(Each => Directory.GetDirectories($"{Each}/Source")));
        }
        foreach (string Module in Modules.Select(Each => Each.Replace('\\', '/')))
        {
            // The build looks for the module's own file in Private alone, and leaves out what it registers when it is elsewhere
            Wrong.AddRange(Files.Find($"{Module}/Private", "Module.cpp").Where(Each => Path.GetDirectoryName(Each)!.Replace('\\', '/') != $"{Module}/Private"
                && File.ReadAllText(Each).Contains("\nIMPLEMENT_MODULE(")).Select(Each => $"{Each}: put it in {Module}/Private, where the build looks for it"));
            foreach (string Part in new[] { "Public", "Private" })
            {
                foreach (string Header in Files.Find($"{Module}/{Part}", ".h"))
                {
                    CheckHeader(Header, Header[($"{Module}/{Part}/".Length)..].Replace("Developer/", ""), Path.GetFileName(Module), Wrong);
                }
            }
        }
        return Wrong;
    }

    static void CheckHeader(string Header, string Include, string Module, List<string> Wrong)
    {
        string[] Parts = Include.Split('/');
        if (Parts[0] != Module)
        {
            Wrong.Add($"{Header}: put it in the folder {Module}, so an include says whose it is");
            return;
        }
        string File = Path.GetFileNameWithoutExtension(Header);
        foreach (Match Type in Declared().Matches(System.IO.File.ReadAllText(Header)))
        {
            string Name = Type.Groups[1].Value;
            Kind? Own = Kinds.FirstOrDefault(Each => Name[0] == Each.Letter && Name.EndsWith(Each.Ending));
            Kind? Said = Kinds.FirstOrDefault(Each => OneKind.Contains(Each.Letter) && Each.Letter != 'A' && Name.EndsWith(Each.Ending) && Name[0] is 'F' or 'M' or 'S');
            if (Own == null || (Said != null && Said != Own))
            {
                Wrong.Add($"{Header}: the letter and the ending of {Name} do not say the same kind");
            }
            else if (Name == File && Parts.Length > 2 && Parts[^2] != Own.Folder)
            {
                Wrong.Add($"{Header}: {Name} belongs in the folder {Own.Folder}");
            }
        }
    }

    /** A class or struct at the start of a line that is defined, not only named */
    [GeneratedRegex(@"^(?:class|struct|enum class)\s+(?:MSTRUCT\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)\s*)?(\w+)\b(?!::)(?![^;{]*;)", RegexOptions.Multiline)]
    private static partial Regex Declared();
}
