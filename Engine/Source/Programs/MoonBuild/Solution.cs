using System.Security;
using System.Security.Cryptography;
using System.Text;

namespace MoonBuild;

// Writes the solution of the engine or of a project, plus what VS Code needs
static class Solution
{
    public static void Write(SourceTree Tree)
    {
        string Name = Tree.ProjectName ?? "Moon";
        List<string> Lines = ["<Solution>", "  <Configurations>"];
        Lines.AddRange(Enum.GetNames<Configuration>().Select(Each => $"    <BuildType Name=\"{Each}\" />"));
        Lines.AddRange(["    <Platform Name=\"x64\" />", "  </Configurations>"]);
        List<Unit> Code = [.. Tree.Units.Where(Each => !Each.IsLibrary && Each.Kind != UnitKind.Tests && Directory.Exists($"{Each.Directory}/Private"))];

        // Only what can start is a program here; the one that F5 starts comes first
        if (Tree.ProjectName == null)
        {
            foreach (Unit Each in Code.Where(Each => Each.Kind == UnitKind.Program).OrderByDescending(Each => Each.Name == "Launcher"))
            {
                Lines.Add($"  <Project Path=\"{WriteProject(Tree, Each.Name, Each, Each.Name)}\" />");
            }
        }
        else
        {
            Lines.Add($"  <Project Path=\"{WriteProject(Tree, $"{Name}Editor", null, $"{Name}Editor")}\" />");
            Lines.Add($"  <Project Path=\"{WriteProject(Tree, $"{Name}Game", null, Name)}\" />");
        }

        // A program builds the modules it uses, so building the solution skips them
        Lines.Add("  <Folder Name=\"/Modules/\">");
        foreach (Unit Each in Code.Where(Each => Each.Kind != UnitKind.Program).OrderBy(Each => Each.Name, StringComparer.Ordinal))
        {
            Lines.Add($"    <Project Path=\"{WriteProject(Tree, Each.Name, Each, null)}\">\n      <Build Project=\"false\" />\n    </Project>");
        }
        Lines.Add("  </Folder>");

        // Code editors need a .NET of the computer for C#, not the one inside the engine
        if (Tree.ProjectName == null && !Files.Full(Environment.ProcessPath!).StartsWith($"{Tree.Folder}/", StringComparison.OrdinalIgnoreCase))
        {
            Lines.Add("  <Project Path=\"Source/Programs/MoonBuild/MoonBuild.csproj\" />");
        }
        Lines.Add("</Solution>");
        Files.WriteIfChanged($"{Tree.Folder}/{Name}.slnx", string.Join("\n", Lines) + "\n");
        if (Tree.ProjectName != null)
        {
            WriteVsCode(Tree);
        }
    }

    /** Writes a project with the files of Code that builds and starts Program, and gives its path */
    static string WriteProject(SourceTree Tree, string Name, Unit? Code, string? Program)
    {
        string Command = $"\"{Tree.Engine.Folder}/Build.bat\"".Replace('/', '\\') + " $(Configuration)"
            + (Tree.ProjectName == null ? "" : $" --project \"{Tree.Folder}\"") + (Program == null ? "" : $" --target {Name}");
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
        if (Code != null)
        {
            string Include = string.Join(";", Code.PrivateInclude.Concat(Code.Include).Concat(Code.GetSeen().SelectMany(Each => Each.Include)).Distinct());
            Text.Append($"    <NMakeIncludeSearchPath>{SecurityElement.Escape(Include)}</NMakeIncludeSearchPath>\n    <AdditionalOptions>/std:c++latest</AdditionalOptions>\n");
        }
        if (Program != null)
        {
            string Started = SecurityElement.Escape($"{Output}/{Program}.exe");
            Text.Append($"    <NMakeOutput>{Started}</NMakeOutput>\n    <LocalDebuggerCommand>{Started}</LocalDebuggerCommand>\n"
                + $"    <LocalDebuggerWorkingDirectory>{SecurityElement.Escape(Tree.Folder)}</LocalDebuggerWorkingDirectory>\n");
        }
        Text.Append("  </PropertyGroup>\n  <ItemGroup>\n");
        foreach (string Each in Code == null ? [] : Files.Find(Code.Directory).Where(Each => IsCode(Each, Code.Directory)))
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
