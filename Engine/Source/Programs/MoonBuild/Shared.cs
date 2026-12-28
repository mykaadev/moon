using System.Diagnostics;
using System.IO.Compression;

namespace MoonBuild;

// Makes the folder and the zip that a player gets
static class Shared
{
    /** Says that the step Name of a share starts, as the editor's Zip Project window reads it */
    public static void BeginStep(string Name) => Console.WriteLine($"Share step: {Name}");

    /** Says how the step that runs went */
    public static void EndStep(string Result) => Console.WriteLine($"Share result: {Result}");

    /** Puts the Shipping game Name of Project in Binaries/Share, tests it, and zips it */
    public static void Make(string Project, string Name)
    {
        GameFacts Facts = new($"{Project}/{Name}.project");
        string Title = Facts.FileTitle, Built = $"{Project}/Binaries/{Configuration.Shipping}";
        string Place = $"{Project}/Binaries/Share", Folder = $"{Place}/{Title}", Program = $"{Folder}/{Title}.exe";

        // The older game goes first, so nobody sends it after a share that failed
        Directory.CreateDirectory(Folder);
        foreach (string Each in Directory.GetFiles(Place, "*.zip"))
        {
            File.Delete(Each);
        }
        foreach (string Each in Directory.GetDirectories(Place).Where(Each => Path.GetFileName(Each) != Title && File.Exists($"{Each}/{Name}.project")))
        {
            Directory.Delete(Each, true);
        }

        BeginStep("Pack");
        GameContent Content = new(Project);
        string SourceText = string.Concat(Files.Find($"{Project}/Source", ".cpp", ".h").Select(File.ReadAllText));
        HashSet<string> LeftOut = Content.FindLeftOut(Facts, SourceText, out int Scenes);
        Files.Copy($"{Built}/ThirdPartyNotices.txt", $"{Folder}/ThirdPartyNotices.txt");
        Files.Copy($"{Project}/{Name}.project", $"{Folder}/{Name}.project");
        Files.Mirror($"{Project}/Content", $"{Folder}/Content", LeftOut);
        Files.Mirror($"{Project}/Config", $"{Folder}/Config");
        Files.Mirror($"{Built}/{Generated.ShippedContent}", $"{Folder}/{Generated.ShippedContent}");

        string Whole = CookAssets(Project, Name, Folder);
        bool bPacks = Facts.bPacked && PackFiles(Project, Name, Folder);

        // Always a fresh copy, as the icon is written into it
        File.Copy($"{Built}/{Name}.exe", Program, true);
        string? Icon = Facts.Icon == "" ? null : Content.FindFile(Facts.Icon) ?? throw new BuildException("error: The icon of the game is missing. Choose another one in Settings, General.");
        ProgramStamp.Write(Program, Facts, Icon);
        if (bPacks && File.Exists($"{Project}/Saved/PackKey.txt"))
        {
            ProgramStamp.WriteKey(Program, File.ReadAllText($"{Project}/Saved/PackKey.txt").Trim());
        }
        List<string> All = Files.Find(Folder);
        string Without = Scenes == 0 ? "" : $", without {Scenes} {(Scenes == 1 ? "scene" : "scenes")}";
        EndStep($"{All.Count} files, {GetSize(All.Sum(Each => new FileInfo(Each).Length))}{Without}{Whole}");

        // Only a start from the copy shows that it needs nothing else of this computer
        BeginStep("Try");
        Test Trial = new("Share", Program, ["-ExitAfterFrames=30"], "dummy", null, FindError);
        if (Trial.Run() is string Wrong)
        {
            throw new BuildException($"{Wrong}\nThere is no zip, as the game does not work from its own folder.");
        }
        EndStep("It starts from its own folder");

        BeginStep("Zip");
        string Zip = $"{Place}/{Title} {Facts.Version}.zip".Replace(" .zip", ".zip");
        ZipFile.CreateFromDirectory(Folder, Zip, CompressionLevel.Optimal, true);
        EndStep($"{Path.GetFileName(Zip)}, {GetSize(new FileInfo(Zip).Length)}");
        Console.WriteLine($"Ready to share: {Zip}");
    }

    /**
     * Puts what is made of its assets into the game in Folder: cut meshes, which load faster, and the shaders of material graphs.
     * Gives what a player misses, or nothing
     */
    static string CookAssets(string Project, string Name, string Folder)
    {
        string Cooked = $"{Folder}/Intermediate/Cooked";
        if (Directory.Exists(Cooked))
        {
            Directory.Delete(Cooked, true);
        }
        if (!Files.Find($"{Project}/Content", ".asset").Any(IsCooked))
        {
            return "";
        }

        if (FindTool(Project, Name) == null)
        {
            return ". Meshes load slowly, and materials do not show their graphs: build the project for Development, then share again";
        }
        RunTool(Project, Name, "The assets cannot be prepared.", Cooked, "asset.cook");
        return "";
    }

    /** Puts the content of the game in Folder into packed files, one for each chunk; false when no tool is built that can */
    static bool PackFiles(string Project, string Name, string Folder)
    {
        if (Directory.Exists($"{Folder}/Packs"))
        {
            Directory.Delete($"{Folder}/Packs", true);
        }
        if (FindTool(Project, Name) == null)
        {
            Console.WriteLine("warning: The files of the game are not packed. Build the project for Development, then share again.");
            return false;
        }
        Console.Write(RunTool(Project, Name, "The files of the game cannot be packed.", null, $"game.pack {Folder}"));

        // They are in the packed files now
        foreach (string Each in new[] { "Content", "Config", Generated.ShippedContent, "Intermediate" }.Select(Each => $"{Folder}/{Each}").Where(Directory.Exists))
        {
            Directory.Delete(Each, true);
        }
        return true;
    }

    /** The command-line tool of the project, or the one that opens every project: what was built last knows today's format. Null when none is */
    static string? FindTool(string Project, string Name)
    {
        string Engine = Files.Full(AppContext.BaseDirectory, "../..");
        string[] Tools = [$"{Project}/Binaries/{Configuration.Development}/{Name}CLI.exe", $"{Engine}/Binaries/{Configuration.Development}/{Programs.ReadyCommandLine}.exe"];
        return Tools.Where(File.Exists).MaxBy(File.GetLastWriteTimeUtc);
    }

    /** What the tool of the project prints for Arguments. It takes cooked files from Cooked, unless that is null. A failure says Problem */
    static string RunTool(string Project, string Name, string Problem, string? Cooked, params string[] Arguments)
    {
        ProcessStartInfo Info = new(FindTool(Project, Name)!, [$"-Project={Project}/{Name}.project", .. Arguments]);
        Info.RedirectStandardOutput = true;
        if (Cooked != null)
        {
            Info.Environment["MOON_COOKED_DATA"] = Cooked;
        }
        using Process Started = Process.Start(Info)!;
        string Text = Started.StandardOutput.ReadToEnd();
        Started.WaitForExit();
        return Started.ExitCode == 0 ? Text : throw new BuildException($"{Text}\nerror: {Problem}");
    }

    /** True when something is made of the asset file at Name for a game */
    static bool IsCooked(string Name)
    {
        using StreamReader Reader = new(Name, System.Text.Encoding.Latin1);
        bool bCooked = false;
        while (Reader.ReadLine() is string Line && !Line.StartsWith("#~ data"))
        {
            bCooked |= Line.Replace(" ", "") is "Type=\"Mesh\"" or "Type=\"MaterialGraph\"";
        }
        return bCooked;
    }

    static string GetSize(long Bytes) => FormattableString.Invariant($"{Bytes / 1048576.0:0.0} MB");

    /** The first error in a started game's text as the compiler writes one, or null */
    static string? FindError(string Text)
    {
        string? Line = Text.Split('\n').FirstOrDefault(Each => Each.Contains("Error: "));
        return Line == null ? null : $"error: {Line[(Line.IndexOf("Error: ") + "Error: ".Length)..]}";
    }
}
