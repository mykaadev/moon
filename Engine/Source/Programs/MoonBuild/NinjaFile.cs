using System.Text;
using System.Text.Json;

namespace MoonBuild;

// Writes the commands that make the units of a tree, for Ninja
class NinjaFile
{
    /** Where the headers of shaders are in the build folder */
    public const string ShaderHeaders = "Generated/Shaders";

    /** CoreMinimal.h, compiled once for all files of a tree */
    const string SharedHeader = "Shared.pch";

    readonly SourceTree Tree;
    readonly string Version;
    readonly StringBuilder Text = new();
    readonly List<Dictionary<string, string>> Commands = [];

    /** Shipping goes without: there a file that forgot to include what it uses is still found */
    readonly bool bShareHeader;

    NinjaFile(SourceTree Tree, string Version)
    {
        this.Tree = Tree;
        this.Version = Version;
        bShareHeader = Tree.Configuration != Configuration.Shipping;
    }

    /** The folder of the programs of Tree */
    public static string GetProgramFolder(SourceTree Tree) => $"{Tree.Folder}/Binaries/{Tree.Configuration}";

    public static string GetProgram(Unit Unit) => $"{GetProgramFolder(Unit.Tree)}/{Unit.FileName}.exe";

    /** The archive of the objects of Unit in the build folder; it only lists them, so it is quick */
    public static string GetArchive(Unit Unit) => $"Libraries/{Unit.Name}.a";

    /** The same for the units of any tree, as a program of Tree finds it */
    string FindArchive(Unit Unit) => Unit.Tree == Tree ? GetArchive(Unit) : $"{Unit.Tree.BuildFolder}/{GetArchive(Unit)}";

    /** The object of Source, a file of Unit, in the build folder */
    public static string GetObject(Unit Unit, string Source)
    {
        string Place = Source.StartsWith(Unit.Directory + "/") ? Source[(Unit.Directory.Length + 1)..] : "Generated/" + Path.GetFileName(Source);
        return $"Objects/{Unit.Name}/{Place}.o";
    }

    /** Writes build.ninja, and compile_commands.json, which code editors read to know the code */
    public static void Write(SourceTree Tree, string Version)
    {
        NinjaFile File = new(Tree, Version);
        File.WriteRules();
        File.WriteSharedHeader();
        foreach (Unit Each in Tree.Units)
        {
            File.WriteUnit(Each);
        }
        Files.WriteIfChanged($"{Tree.BuildFolder}/build.ninja", File.Text.ToString());
        JsonSerializerOptions Options = new(JsonSerializerOptions.Default);
        Options.WriteIndented = true;
        Files.WriteIfChanged($"{Tree.Folder}/Intermediate/compile_commands.json", JsonSerializer.Serialize(File.Commands, Options));
    }

    void WriteRules()
    {
        string Tool = typeof(NinjaFile).Assembly.Location.Replace('\\', '/');
        string DotNet = Environment.ProcessPath!.Replace('\\', '/');
        string Compile = $"{Toolchain.SystemFlags} $flags -fdiagnostics-color=always -MD -MF $out.d -c $in -o $out";
        Text.Append("# Generated file. Changes are overwritten on the next build.\n\nninja_required_version = 1.10\nbuilddir = .\n\n");
        Text.Append($"rule cpp\n  command = {Toolchain.CppCompiler} {Toolchain.GetFlags(Tree.Configuration)} {Toolchain.CppFlags} {Compile}\n  deps = gcc\n  depfile = $out.d\n  description = Compiling $name\n\n");
        Text.Append($"rule header\n  command = {Toolchain.CppCompiler} {Toolchain.GetFlags(Tree.Configuration)} {Toolchain.CppFlags} -x c++-header -fpch-instantiate-templates {Compile}\n  deps = gcc\n  depfile = $out.d\n  description = Compiling $name for all files\n\n");
        Text.Append($"rule c\n  command = {Toolchain.CCompiler} {Toolchain.GetFlags(Tree.Configuration)} {Compile}\n  deps = gcc\n  depfile = $out.d\n  description = Compiling $name\n\n");
        Text.Append($"rule archive\n  command = cmd /c \"(if exist $old del $old) && {Toolchain.Archiver} qcs --thin $out @$out.rsp\"\n  rspfile = $out.rsp\n  rspfile_content = $in\n  description = Collecting $name\n\n");

        string Link = $"{Toolchain.CppCompiler} {Toolchain.GetFlags(Tree.Configuration)} -o $out @$out.rsp {Toolchain.GetLinkFlags(Tree.Configuration)} $system";
        Text.Append($"rule link\n  command = cmd /c \"{GetReplaceCommand("$old", Link)}\"\n"
            + "  rspfile = $out.rsp\n  rspfile_content = $in $archives $views\n  description = Linking $name\n\n");
        // Every module's shaders may import the engine's: Common, PostProcess and the rest
        string EngineShaders = $"{Tree.Engine.Folder}/Source/Engine/Rendering/Shaders";
        Text.Append($"rule shader\n  command = {Escape(Quote(Toolchain.GetShaderCompiler(Tree.Engine.Folder)))} $in -I {Escape(Quote(EngineShaders))} -target spirv -fvk-use-entrypoint-name -O2 -o $spirv "
            + "-reflection-json $reflection -depfile $spirv.d\n  depfile = $spirv.d\n  description = Compiling the shader $name\n\n");
        Text.Append($"rule embed\n  command = {Escape(Quote(DotNet))} {Escape(Quote(Tool))} embed $name $in\n  restat = 1\n  description = Embedding the shader $name\n\n");
    }

    /**
     * The command for the shell that makes Program again with Make, also while Program runs: Windows allows renaming
     * a running program but not writing it. An older one may still run too, so each gets a new name, and those that
     * no longer run are deleted. RANDOM alone is the same for a whole second
     */
    public static string GetReplaceCommand(string Program, string Make) =>
        $"(if exist {Program} move /y {Program} {Program}.%RANDOM%%TIME:~-2%.old >nul) && {Make} && (del /q {Program}*.old >nul 2>nul & ver >nul)";

    void WriteSharedHeader()
    {
        if (bShareHeader)
        {
            Unit Core = Tree.Engine.Units.First(Each => Each.Name == "Core");
            Text.Append($"build {SharedHeader}: header {EscapePath($"{Core.Directory}/Public/Core/CoreMinimal.h")}\n  flags = {Escape(GetFlags(Core))}\n  name = CoreMinimal.h\n\n");
        }
    }

    void WriteUnit(Unit Unit)
    {
        string Headers = WriteShaders(Unit);
        List<string> Objects = [];
        string Flags = GetFlags(Unit);
        Text.Append($"# {Unit.Name}\n{Unit.Name}Flags = {Escape(Flags)}\n");
        foreach (string Source in Unit.Sources)
        {
            bool bCpp = Source.EndsWith(".cpp");
            string Object = GetObject(Unit, Source);
            Objects.Add(Object);
            string Own = Path.GetFileName(Source) == $"M{Unit.Name}Module.cpp" ? $" -DENGINE_MODULE_NAME={Unit.Name}" : "";
            bool bShared = bShareHeader && bCpp && !Unit.IsLibrary;
            Text.Append($"build {EscapePath(Object)}: {(bCpp ? "cpp" : "c")} {EscapePath(Source)}{(bShared ? " | " + SharedHeader : "")}{(Headers == "" ? "" : " ||" + Headers)}\n"
                + $"  flags = ${{{Unit.Name}Flags}}{Own}{(bShared ? " -include-pch " + SharedHeader : "")}\n  name = {Path.GetFileName(Source)}\n");
            if (!Unit.IsLibrary)
            {
                Dictionary<string, string> Command = [];
                Command["directory"] = Tree.BuildFolder;
                Command["file"] = Source;
                Command["command"] = $"{Toolchain.CppCompiler} {Toolchain.GetFlags(Tree.Configuration)} {Toolchain.CppFlags} {Toolchain.SystemFlags} {Flags}{Own} -c \"{Source}\"";
                Commands.Add(Command);
            }
        }
        if (Objects.Count > 0)
        {
            string In = string.Concat(Objects.Select(Each => " " + EscapePath(Each)));
            if (Unit.IsProgram)
            {
                WriteLink(Unit, In);
            }
            else
            {
                // The archiver only adds, so the old archive goes first
                Text.Append($"build {GetArchive(Unit)}: archive{In}\n  old = {GetArchive(Unit).Replace('/', '\\')}\n  name = {Unit.Name}\n");
            }
        }
        Text.Append('\n');
    }

    void WriteLink(Unit Unit, string Objects)
    {
        // Each before what it uses, as the linker wants
        List<Unit> Linked = Unit.GetLinked();
        Linked.Reverse();
        List<string> Archives = [.. Linked.Where(Each => Each.Sources.Count > 0).Select(FindArchive)];
        string Waits = string.Concat(Archives.Select(Each => " " + EscapePath(Each)));
        string Files = string.Concat(Archives.Select(Each => " " + Escape(Quote(Each))));
        string System = string.Concat(Linked.SelectMany(Each => Each.System).Distinct().Select(Each => $" -l{Each}"));

        // The .pdb carries how to show our types, so every debugger that reads it knows them
        List<string> Views = Tree.Configuration == Configuration.Shipping ? [] : [.. Linked.Append(Unit).SelectMany(Each => Each.Views)];
        Waits += string.Concat(Views.Select(Each => " " + EscapePath(Each)));
        string Shown = string.Concat(Views.Select(Each => " -Xlinker " + Escape(Quote($"-Xlink=-natvis:{Each}"))));
        Text.Append($"build {EscapePath(GetProgram(Unit))}: link{Objects} |{Waits}\n  archives ={Files}\n  views ={Shown}\n  system ={System}\n  name = {Unit.FileName}\n  old = {Escape(Quote(GetProgram(Unit).Replace('/', '\\')))}\n"
            + $"build {Unit.Name}: phony {EscapePath(GetProgram(Unit))}\n");
    }

    /** Writes the commands of the shaders of Unit; a new build tool embeds them again, as it writes the headers */
    string WriteShaders(Unit Unit)
    {
        string Headers = "";
        foreach (string Source in Unit.Shaders)
        {
            string Name = Path.GetFileNameWithoutExtension(Source);
            string Base = $"{ShaderHeaders}/{Name}";
            Text.Append($"build {Base}.spv {Base}.json: shader {EscapePath(Source)}\n  spirv = {Base}.spv\n  reflection = {Base}.json\n  name = {Name}\n"
                + $"build {Base}.spv.h {Base}.layout.h: embed {Base}.spv {Base}.json | {EscapePath(typeof(NinjaFile).Assembly.Location.Replace('\\', '/'))}\n  name = {Name}\n");
            Headers += $" {Base}.spv.h {Base}.layout.h";
        }
        return Headers;
    }

    string GetFlags(Unit Unit)
    {
        List<Unit> Seen = Unit.GetSeen();
        IEnumerable<string> Defines = Unit.Defines.Concat(Unit.PrivateDefines).Concat(Seen.SelectMany(Each => Each.Defines));
        if (!Unit.IsLibrary)
        {
            Defines = Toolchain.GetDefines(Tree.Configuration, Version).Concat(Defines);
        }
        List<string> Flags = [.. Defines.Distinct().Select(Each => Quote("-D" + Each.Replace("\"", "\\\"")))];

        // Ninja knows the headers of shaders by their place in the build folder, so the compiler must name them so too
        Flags.AddRange(Unit.PrivateInclude.Concat(Unit.Include).Select(Each => "-I" + Quote(Each == $"{Tree.BuildFolder}/Generated" ? "Generated" : Each)));
        Flags.AddRange(Seen.Where(Each => !Each.IsLibrary).SelectMany(Each => Each.Include).Select(Each => "-I" + Quote(Each)));

        // Messages name the file of the code. A player must not see the folders of this computer in them
        if (Tree.Configuration == Configuration.Shipping)
        {
            Flags.AddRange(new[] { Tree.Folder, Tree.Engine.Folder }.Distinct().Select(Each => Quote($"-ffile-prefix-map={Each}/=")));
        }

        // The code of others gives no warnings, and is fast in Debug too: nobody looks for mistakes in it
        Flags.AddRange(Seen.Where(Each => Each.IsLibrary).SelectMany(Each => Each.Include).Select(Each => "-isystem " + Quote(Each)));
        Flags.AddRange(Unit.IsLibrary ? Unit.Flags.Select(Quote).Append("-O2 -w") : [Toolchain.OwnFlags]);
        return string.Join(" ", Flags);
    }


    static string Quote(string Text) => Text.Contains(' ') ? $"\"{Text}\"" : Text;

    /** Text as Ninja reads it in a setting, and a path as it reads it in a list */
    static string Escape(string Text) => Text.Replace("$", "$$");
    public static string EscapePath(string Text) => Escape(Text).Replace(":", "$:").Replace(" ", "$ ");
}
