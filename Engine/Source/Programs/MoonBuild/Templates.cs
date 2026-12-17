namespace MoonBuild;

// The code a new project starts with, built and run with engine tests
static class Templates
{
    /** The name of the module made of the code that "Add code" gives a project */
    public const string ModuleName = "CodeTemplate";

    /** Writes the code of the template with a name filled in. Gives the folder of its module */
    public static List<string> Write(SourceTree Engine)
    {
        string From = $"{Engine.Folder}/Templates/Code";
        string To = $"{Engine.Folder}/Intermediate/Build/{ModuleName}";
        foreach (string Each in Files.Find($"{From}/Source"))
        {
            string Target = To + Fill(Each[From.Length..]);
            Files.WriteIfChanged(Target, Fill(File.ReadAllText(Each)));
        }
        return Directory.Exists($"{To}/Source/{ModuleName}") ? [$"{To}/Source/{ModuleName}"] : [];
    }

    static string Fill(string Text) => Text.Replace("{{ProjectName}}", ModuleName).Replace("__ProjectName__", ModuleName);
}
