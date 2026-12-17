using System.Security;
using System.Security.Cryptography;
using System.Text;

namespace MoonBuild;

// Writes the solution of the engine, Moon.slnx, or of a project, <Name>.slnx, and what VS Code needs. They are a view of the
// code: each Build button calls the engine's own build
static class Solution
{
    public static void Write(SourceTree Tree)
    {
        bool bEngine = Tree.ProjectName == null;
        string Name = Tree.ProjectName ?? "Moon";
        List<string> Lines = ["<Solution>", "  <Configurations>"];
        Lines.AddRange(Enum.GetNames<Configuration>().Select(Each => $"    <BuildType Name=\"{Each}\" />"));
        Lines.AddRange(["    <Platform Name=\"x64\" />", "  </Configurations>"]);
        List<Unit> Modules = [.. Tree.Units.Where(Each => !Each.IsLibrary && Each.Kind != UnitKind.Tests && Directory.Exists($"{Each.Directory}/Private"))];

        // The program that F5 starts comes first
        string Started = bEngine ? "Launcher" : Name;
        foreach (Unit Each in Modules.OrderByDescending(Each => Each.Name == Started).ThenBy(Each => Each.Name, StringComparer.Ordinal))
        {
            string ProjectFile = $"Intermediate/Solution/{Each.Name}.vcxproj";
            WriteProject(Tree, Each, $"{Tree.Folder}/{ProjectFile}");
            Lines.Add($"  <Project Path=\"{ProjectFile}\" />");
        }
        if (bEngine)
        {
            Lines.Add("  <Project Path=\"Source/Programs/MoonBuild/MoonBuild.csproj\" />");
        }
        Lines.Add("</Solution>");
        Files.WriteIfChanged($"{Tree.Folder}/{Name}.slnx", string.Join("\n", Lines) + "\n");
        if (!bEngine)
        {
            WriteVsCode(Tree);
        }
    }

    /** A project whose files are those of Unit, and whose Build button builds its program, or the whole tree for a module */
    static void WriteProject(SourceTree Tree, Unit Unit, string Target)
    {
        string Build = $"\"{Tree.Engine.Folder}/Build.bat\"".Replace('/', '\\');
        string Project = Tree.ProjectName == null ? "" : $" --project \"{Tree.Folder}\"";
        string Which = Unit.Kind == UnitKind.Program ? $" --target {Unit.Name}" : "";
        string Program = Unit.Kind == UnitKind.Program ? Unit.Name : Tree.ProjectName != null ? $"{Tree.ProjectName}Editor" : "Launcher";
        string Include = string.Join(";", Unit.PrivateInclude.Concat(Unit.Include).Concat(Unit.GetSeen().SelectMany(Each => Each.Include)).Distinct());
        StringBuilder Text = new("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<Project DefaultTargets=\"Build\" xmlns=\"http://schemas.microsoft.com/developer/msbuild/2003\">\n");
        Text.Append("  <ItemGroup Label=\"ProjectConfigurations\">\n");
        foreach (string Each in Enum.GetNames<Configuration>())
        {
            Text.Append($"    <ProjectConfiguration Include=\"{Each}|x64\">\n      <Configuration>{Each}</Configuration>\n      <Platform>x64</Platform>\n    </ProjectConfiguration>\n");
        }
        Text.Append($"  </ItemGroup>\n  <PropertyGroup Label=\"Globals\">\n    <ProjectGuid>{{{MakeId(Unit.Name)}}}</ProjectGuid>\n    <Keyword>MakeFileProj</Keyword>\n  </PropertyGroup>\n"
            + "  <Import Project=\"$(VCTargetsPath)\\Microsoft.Cpp.Default.props\" />\n  <PropertyGroup Label=\"Configuration\">\n"
            + "    <ConfigurationType>Makefile</ConfigurationType>\n    <PlatformToolset>$(DefaultPlatformToolset)</PlatformToolset>\n  </PropertyGroup>\n"
            + "  <Import Project=\"$(VCTargetsPath)\\Microsoft.Cpp.props\" />\n  <PropertyGroup>\n"
            + $"    <NMakeBuildCommandLine>{SecurityElement.Escape($"{Build} $(Configuration){Project}{Which}")}</NMakeBuildCommandLine>\n"
            + $"    <NMakeReBuildCommandLine>{SecurityElement.Escape($"{Build} $(Configuration){Project}{Which} --clean")}</NMakeReBuildCommandLine>\n"
            + $"    <NMakeOutput>{SecurityElement.Escape($"{Tree.Folder}/Binaries/$(Configuration)/{Program}.exe")}</NMakeOutput>\n"
            + $"    <NMakeIncludeSearchPath>{SecurityElement.Escape(Include)}</NMakeIncludeSearchPath>\n"
            + "    <AdditionalOptions>/std:c++latest</AdditionalOptions>\n"
            + $"    <LocalDebuggerCommand>{SecurityElement.Escape($"{Tree.Folder}/Binaries/$(Configuration)/{Program}.exe")}</LocalDebuggerCommand>\n"
            + $"    <LocalDebuggerWorkingDirectory>{SecurityElement.Escape(Tree.Folder)}</LocalDebuggerWorkingDirectory>\n  </PropertyGroup>\n  <ItemGroup>\n");
        foreach (string Each in Files.Find(Unit.Directory).Where(Each => IsCode(Each, Unit.Directory)))
        {
            Text.Append($"    <{(Each.EndsWith(".cpp") ? "ClCompile" : Each.EndsWith(".h") ? "ClInclude" : "None")} Include=\"{SecurityElement.Escape(Each)}\" />\n");
        }
        Text.Append("  </ItemGroup>\n  <Import Project=\"$(VCTargetsPath)\\Microsoft.Cpp.targets\" />\n</Project>\n");
        Files.WriteIfChanged(Target, Text.ToString());
    }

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
