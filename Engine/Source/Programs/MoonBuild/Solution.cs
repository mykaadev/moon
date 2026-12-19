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

        // Only the widest target builds with the solution, as two builds at once share a folder
        string Built = Tree.ProjectName == null ? "Engine" : $"{Name}Editor";
        StringBuilder Text = new("\nMicrosoft Visual Studio Solution File, Format Version 12.00\n# Visual Studio Version 17\n"
            + "VisualStudioVersion = 17.0.31903.59\nMinimumVisualStudioVersion = 10.0.40219.1\n");
        StringBuilder Mapped = new();
        foreach (string Each in Written)
        {
            string Target = Path.GetFileNameWithoutExtension(Each), Id = MakeId(Target);
            Text.Append($"Project(\"{{{CppType}}}\") = \"{Target}\", \"{Each.Replace('/', '\\')}\", \"{{{Id}}}\"\nEndProject\n");
            foreach (string Configuration in Enum.GetNames<Configuration>())
            {
                Mapped.Append($"\t\t{{{Id}}}.{Configuration}|x64.ActiveCfg = {Configuration}|x64\n" + (Target == Built ? $"\t\t{{{Id}}}.{Configuration}|x64.Build.0 = {Configuration}|x64\n" : ""));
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
        if (Tree.ProjectName != null)
        {
            WriteVsCode(Tree);
        }
    }

    /** Writes a project of Code that builds Target, all for "", and starts Program */
    static string WriteProject(SourceTree Tree, string Name, List<Unit> Code, string Target, string Program)
    {
        string Command = $"\"{Tree.Engine.Folder}/Build.bat\"".Replace('/', '\\') + " $(Configuration)"
            + (Tree.ProjectName == null ? "" : $" --project \"{Tree.Folder}\"") + (Target == "" ? "" : $" --target {Target}");
        string Output = $"{Tree.Folder}/Binaries/$(Configuration)";
        StringBuilder Text = new("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<Project DefaultTargets=\"Build\" xmlns=\"http://schemas.microsoft.com/developer/msbuild/2003\">\n");
        Text.Append("  <ItemGroup Label=\"ProjectConfigurations\">\n");
        foreach (string Each in Enum.GetNames<Configuration>())
        {
            Text.Append($"    <ProjectConfiguration Include=\"{Each}|x64\">\n      <Configuration>{Each}</Configuration>\n      <Platform>x64</Platform>\n    </ProjectConfiguration>\n");
        }
        Text.Append($"  </ItemGroup>\n  <PropertyGroup Label=\"Globals\">\n    <ProjectGuid>{{{MakeId(Name)}}}</ProjectGuid>\n    <Keyword>MakeFileProj</Keyword>\n  </PropertyGroup>\n"
            + GetImport("Microsoft.Cpp.Default.props") + "  <PropertyGroup Label=\"Configuration\">\n"
            + "    <ConfigurationType>Makefile</ConfigurationType>\n    <PlatformToolset>$(DefaultPlatformToolset)</PlatformToolset>\n  </PropertyGroup>\n"
            + GetImport("Microsoft.Cpp.props") + "  <PropertyGroup>\n"
            + $"    <NMakeBuildCommandLine>{SecurityElement.Escape(Command)}</NMakeBuildCommandLine>\n"
            + $"    <NMakeReBuildCommandLine>{SecurityElement.Escape(Command)} --clean</NMakeReBuildCommandLine>\n");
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
            Text.Append($"    <{(Each.EndsWith(".cpp") ? "ClCompile" : Each.EndsWith(".h") ? "ClInclude" : "None")} Include=\"{SecurityElement.Escape(Each)}\" />\n");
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

    /** The units of a tree with code of their own, without libraries and tests */
    static List<Unit> GetCode(SourceTree Tree) => [.. Tree.Units.Where(Each => !Each.IsLibrary && Each.Kind != UnitKind.Tests && Directory.Exists($"{Each.Directory}/Private"))];

    /** The line that takes a file of Visual Studio into a project, where there is one */
    static string GetImport(string Name) => $"  <Import Project=\"$(VCTargetsPath)\\{Name}\" Condition=\"Exists('$(VCTargetsPath)\\{Name}')\" />\n";
    /** The Build and Start buttons of VS Code for a project, unless it has its own */
    static void WriteVsCode(SourceTree Tree)
    {
        string Build = $"{Tree.Engine.Folder}/Build.bat";
        string Folder = $"{Tree.Folder}/.vscode";
        if (!File.Exists($"{Folder}/tasks.json"))
        {
            Files.WriteIfChanged($"{Folder}/tasks.json", $$"""
                {
                    "version": "2.0.0",
                    "tasks": [
                        {
                            "label": "Build",
                            "type": "process",
                            "command": "{{Build}}",
                            "args": ["Debug", "--project", "${workspaceFolder}"],
                            "group": { "kind": "build", "isDefault": true },
                            "problemMatcher": "$gcc"
                        }
                    ]
                }

                """.Replace("\r", ""));
        }
        if (!File.Exists($"{Folder}/launch.json"))
        {
            string Start(string Title, string Program) => $$"""
                        {
                            "name": "{{Title}}",
                            "type": "cppdbg",
                            "request": "launch",
                            "program": "${workspaceFolder}/Binaries/Debug/{{Program}}.exe",
                            "cwd": "${workspaceFolder}",
                            "MIMode": "gdb",
                            "preLaunchTask": "Build"
                        }
                """.Replace("\r", "");
            Files.WriteIfChanged($"{Folder}/launch.json", "{\n    \"version\": \"0.2.0\",\n    \"configurations\": [\n"
                + $"{Start("Editor", $"{Tree.ProjectName}Editor")},\n{Start("Game", Tree.ProjectName!)}\n    ]\n}}\n");
        }
    }

    static bool IsCode(string Name, string Folder)
    {
        string Inside = Name[(Folder.Length + 1)..];
        return !Inside.StartsWith("Content/") && (Inside.EndsWith(".cpp") || Inside.EndsWith(".h") || Inside.EndsWith(".cs") || Inside.EndsWith(".slang"));
    }

    /** The same id for the same name, so the solution does not change at each build */
    static string MakeId(string Name) => new Guid(MD5.HashData(Encoding.UTF8.GetBytes("Moon." + Name))).ToString().ToUpperInvariant();
}
