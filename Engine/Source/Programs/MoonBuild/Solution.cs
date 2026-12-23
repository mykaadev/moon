using System.Security;
using System.Security.Cryptography;
using System.Text;

namespace MoonBuild;

// Writes the solution of the engine or of a project, plus what VS Code needs
static class Solution
{
    /** The kinds of project a solution knows: C++, and C# of the new kind */
    const string CppType = "8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942";
    const string CSharpType = "9A19103F-16F7-4668-BE54-9A1E7A4F7556";

    public static void Write(SourceTree Tree)
    {
        string Name = Tree.ProjectName ?? "Moon";
        List<Unit> Code = GetCode(Tree);
        List<Unit> Modules = [.. Code.Where(Each => Each.Kind != UnitKind.Program)];

        // Each target starts a program, F5 the first; the modules go with Engine or the editor
        List<string> Written = [];
        if (Tree.ProjectName == null)
        {
            foreach (Unit Each in Code.Where(Each => Each.Kind == UnitKind.Program).OrderByDescending(Each => Each.Name == "Launcher"))
            {
                Written.Add(WriteProject(Tree, Each.Name, [Each], Each.Name, Each.Name));
            }
            Written.Add(WriteProject(Tree, "Engine", Modules, "", "Launcher"));
        }
        else
        {
            Written.Add(WriteProject(Tree, $"{Name}Editor", Modules, $"{Name}Editor", $"{Name}Editor"));
            Written.Add(WriteProject(Tree, $"{Name}Game", [], $"{Name}Game", Name));

            // The engine's code, to read and step through; it starts the project's editor
            Written.Add(WriteProject(Tree, "Engine", GetCode(Tree.Engine), $"{Name}Editor", $"{Name}Editor"));
        }

        // A project of an older solution would stay a target in the code editor
        string Folder = $"{Tree.Folder}/Intermediate/Solution";
        foreach (string Old in Directory.GetFiles(Folder, "*.vcxproj").Where(Each => !Written.Contains($"Intermediate/Solution/{Path.GetFileName(Each)}")))
        {
            File.Delete(Old);
        }
        File.Delete($"{Tree.Folder}/{Name}.slnx");

        // The widest target builds first: a rebuild then cleans once, and the others find all of it ready
        string Widest = GetWidest(Tree);
        StringBuilder Text = new("\nMicrosoft Visual Studio Solution File, Format Version 12.00\n# Visual Studio Version 17\n"
            + "VisualStudioVersion = 17.0.31903.59\nMinimumVisualStudioVersion = 10.0.40219.1\n");
        StringBuilder Mapped = new();
        foreach (string Each in Written)
        {
            string Target = Path.GetFileNameWithoutExtension(Each), Id = MakeId(Target);
            Text.Append($"Project(\"{{{CppType}}}\") = \"{Target}\", \"{Each.Replace('/', '\\')}\", \"{{{Id}}}\"\n"
                + (Target == Widest ? "" : $"\tProjectSection(ProjectDependencies) = postProject\n\t\t{{{MakeId(Widest)}}} = {{{MakeId(Widest)}}}\n\tEndProjectSection\n") + "EndProject\n");
            foreach (string Configuration in Enum.GetNames<Configuration>())
            {
                Mapped.Append($"\t\t{{{Id}}}.{Configuration}|x64.ActiveCfg = {Configuration}|x64\n\t\t{{{Id}}}.{Configuration}|x64.Build.0 = {Configuration}|x64\n");
            }
        }

        // Code editors need a .NET of the computer for C#, not the one inside the engine
        if (Tree.ProjectName == null && !Files.Full(Environment.ProcessPath!).StartsWith($"{Tree.Folder}/", StringComparison.OrdinalIgnoreCase))
        {
            string Id = MakeId("MoonBuild.csproj");
            Text.Append($"Project(\"{{{CSharpType}}}\") = \"MoonBuild\", \"Source\\Programs\\MoonBuild\\MoonBuild.csproj\", \"{{{Id}}}\"\nEndProject\n");
            foreach (string Configuration in Enum.GetNames<Configuration>())
            {
                Mapped.Append($"\t\t{{{Id}}}.{Configuration}|x64.ActiveCfg = {(Configuration == "Debug" ? "Debug" : "Release")}|Any CPU\n");
            }
        }
        Text.Append("Global\n\tGlobalSection(SolutionConfigurationPlatforms) = preSolution\n");
        Text.Append(string.Concat(Enum.GetNames<Configuration>().Select(Each => $"\t\t{Each}|x64 = {Each}|x64\n")));
        Text.Append($"\tEndGlobalSection\n\tGlobalSection(ProjectConfigurationPlatforms) = postSolution\n{Mapped}\tEndGlobalSection\n"
            + "\tGlobalSection(SolutionProperties) = preSolution\n\t\tHideSolutionNode = FALSE\n\tEndGlobalSection\nEndGlobal\n");
        Files.WriteIfChanged($"{Tree.Folder}/{Name}.sln", Text.ToString().Replace("\n", "\r\n"));
        WriteVsCode(Tree);
    }

    /** Writes a project of Code that builds Target, all for "", and starts Program */
    static string WriteProject(SourceTree Tree, string Name, List<Unit> Code, string Target, string Program)
    {
        // The commands that build Built, where Condition holds
        string GetCommands(string Built, string Condition)
        {
            string Command = SecurityElement.Escape($"\"{Tree.Engine.Folder}/Build.bat\"".Replace('/', '\\') + " $(Configuration)"
                + (Tree.ProjectName == null ? "" : $" --project \"{Tree.Folder}\"") + (Built == "" ? "" : $" --target {Built}"));
            return $"    <NMakeBuildCommandLine{Condition}>{Command}</NMakeBuildCommandLine>\n"
                + $"    <NMakeReBuildCommandLine{Condition}>{Command}{(Name == GetWidest(Tree) ? " --clean" : "")}</NMakeReBuildCommandLine>\n";
        }
        string Output = $"{Tree.Folder}/Binaries/$(Configuration)";
        StringBuilder Text = new("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<Project DefaultTargets=\"Build\" xmlns=\"http://schemas.microsoft.com/developer/msbuild/2003\">\n");
        Text.Append("  <ItemGroup Label=\"ProjectConfigurations\">\n");
        foreach (string Each in Enum.GetNames<Configuration>())
        {
            Text.Append($"    <ProjectConfiguration Include=\"{Each}|x64\">\n      <Configuration>{Each}</Configuration>\n      <Platform>x64</Platform>\n    </ProjectConfiguration>\n");
        }
        Text.Append($"  </ItemGroup>\n  <PropertyGroup Label=\"Globals\">\n    <ProjectGuid>{{{MakeId(Name)}}}</ProjectGuid>\n    <Keyword>MakeFileProj</Keyword>\n"
            // Only the build knows all files a program is made of, so code editors always ask it
            + $"    <DisableFastUpToDateCheck>true</DisableFastUpToDateCheck>\n  </PropertyGroup>\n"
            + GetImport("Microsoft.Cpp.Default.props") + "  <PropertyGroup Label=\"Configuration\">\n"
            + "    <ConfigurationType>Makefile</ConfigurationType>\n    <PlatformToolset>$(DefaultPlatformToolset)</PlatformToolset>\n  </PropertyGroup>\n"
            + GetImport("Microsoft.Cpp.props") + "  <PropertyGroup>\n"
            + GetCommands(Target, ""));
        if (Tree.ProjectName != null && Target == GetWidest(Tree))
        {
            // Shipping has no editor, so the game is built in its place
            Text.Append(GetCommands($"{Tree.ProjectName}Game", $" Condition=\"'$(Configuration)'=='{Configuration.Shipping}'\""));
        }
        if (Code.Count > 0)
        {
            IEnumerable<string> Paths = Code.SelectMany(Each => Each.PrivateInclude.Concat(Each.Include).Concat(Each.GetSeen().SelectMany(Seen => Seen.Include)));
            Text.Append($"    <NMakeIncludeSearchPath>{SecurityElement.Escape(string.Join(";", Paths.Distinct()))}</NMakeIncludeSearchPath>\n"
                + "    <AdditionalOptions>/std:c++latest</AdditionalOptions>\n");
        }
        string Started = SecurityElement.Escape($"{Output}/{Program}.exe");
        Text.Append($"    <NMakeOutput>{Started}</NMakeOutput>\n    <LocalDebuggerCommand>{Started}</LocalDebuggerCommand>\n"
            + $"    <LocalDebuggerWorkingDirectory>{SecurityElement.Escape(Tree.Folder)}</LocalDebuggerWorkingDirectory>\n");
        Text.Append("  </PropertyGroup>\n  <ItemGroup>\n");
        foreach (string Each in Code.SelectMany(Unit => Files.Find(Unit.Directory).Where(Each => IsCode(Each, Unit.Directory))))
        {
            string Item = Path.GetExtension(Each) switch { ".cpp" => "ClCompile", ".h" => "ClInclude", ".natvis" => "Natvis", _ => "None" };
            Text.Append($"    <{Item} Include=\"{SecurityElement.Escape(Each)}\" />\n");
        }

        // Our own targets, as only Visual Studio brings those for C++
        Text.Append($"  </ItemGroup>\n{GetImport("Microsoft.Cpp.targets")}"
            + "  <Target Name=\"Build\">\n    <Exec Command=\"$(NMakeBuildCommandLine)\" />\n  </Target>\n"
            + "  <Target Name=\"Rebuild\">\n    <Exec Command=\"$(NMakeReBuildCommandLine)\" />\n  </Target>\n"
            + $"  <Target Name=\"Clean\">\n    <RemoveDir Directories=\"{SecurityElement.Escape($"{Tree.Folder}/Intermediate/Build/$(Configuration);{Output}")}\" />\n  </Target>\n</Project>\n");
        string Place = $"Intermediate/Solution/{Name}.vcxproj";
        Files.WriteIfChanged($"{Tree.Folder}/{Place}", Text.ToString());
        return Place;
    }

    /** The target that builds what all others of the solution need */
    static string GetWidest(SourceTree Tree) => Tree.ProjectName == null ? "Engine" : $"{Tree.ProjectName}Editor";

    /** The units of a tree with code of their own, without libraries and tests */
    static List<Unit> GetCode(SourceTree Tree) => [.. Tree.Units.Where(Each => !Each.IsLibrary && Each.Kind != UnitKind.Tests && Directory.Exists($"{Each.Directory}/Private"))];

    /** The line that takes a file of Visual Studio into a project, where there is one */
    static string GetImport(string Name) => $"  <Import Project=\"$(VCTargetsPath)\\{Name}\" Condition=\"Exists('$(VCTargetsPath)\\{Name}')\" />\n";

    /** The Build and Start buttons of VS Code, and the extension they need, unless the folder has its own */
    static void WriteVsCode(SourceTree Tree)
    {
        string Folder = $"{Tree.Folder}/.vscode";
        void WriteOnce(string Name, string Text)
        {
            if (!File.Exists($"{Folder}/{Name}"))
            {
                Files.WriteIfChanged($"{Folder}/{Name}", Text.Replace("\r", "") + "\n");
            }
        }
        string Project = Tree.ProjectName == null ? "" : ", \"--project\", \"${workspaceFolder}\"";
        WriteOnce("tasks.json", $$"""
            {
                "version": "2.0.0",
                "tasks": [
                    {
                        "label": "Build",
                        "type": "process",
                        "command": "{{Tree.Engine.Folder}}/Build.bat",
                        "args": ["Debug"{{Project}}],
                        "group": { "kind": "build", "isDefault": true },
                        "problemMatcher": "$gcc"
                    }
                ]
            }
            """);
        string Start(string Title, string Program) => $$"""
                    {
                        "name": "{{Title}}",
                        "type": "cppvsdbg",
                        "request": "launch",
                        "program": "${workspaceFolder}/Binaries/Debug/{{Program}}.exe",
                        "cwd": "${workspaceFolder}",
                        "preLaunchTask": "Build"
                    },
            """;
        string Starts = Tree.ProjectName == null ? $"{Start("Launcher", "Launcher")}\n{Start("Insights", "Insights")}"
            : $"{Start("Editor", $"{Tree.ProjectName}Editor")}\n{Start("Game", Tree.ProjectName)}";
        WriteOnce("launch.json", $$"""
            {
                "version": "0.2.0",
                "configurations": [
            {{Starts}}
                    {
                        "name": "Attach to a running program",
                        "type": "cppvsdbg",
                        "request": "attach",
                        "processId": "${command:pickProcess}"
                    }
                ]
            }
            """);
        WriteOnce("extensions.json", """
            {
                "recommendations": ["ms-vscode.cpptools"]
            }
            """);
    }

    static bool IsCode(string Name, string Folder)
    {
        string Inside = Name[(Folder.Length + 1)..];
        return !Inside.StartsWith("Content/") && (Inside.EndsWith(".cpp") || Inside.EndsWith(".h") || Inside.EndsWith(".cs") || Inside.EndsWith(".slang") || Inside.EndsWith(".natvis"));
    }

    /** The same id for the same name, so the solution does not change at each build */
    static string MakeId(string Name) => new Guid(MD5.HashData(Encoding.UTF8.GetBytes("Moon." + Name))).ToString().ToUpperInvariant();
}
