using System.Diagnostics;
using System.Text;
using System.Text.Json.Nodes;

namespace MoonBuild;

// One test: a program that must end with 0, and a check of what it wrote
class Test
{
    public readonly string Name;

    /** The time a test has, so one that hangs does not stop the others */
    static readonly TimeSpan Longest = TimeSpan.FromMinutes(3);

    readonly string Program;
    readonly string[] Arguments;

    /** Where windows go: "dummy" nowhere, "offscreen" into pictures; empty for a test without one */
    readonly string Screen;

    /** The folder for what the test writes, emptied before it; null for a test that writes nothing */
    readonly string? Output;

    /** Gives what is wrong in the text of the program, or null */
    readonly Func<string, string?>? Check;

    /** What must be done once before the test, which gives what went wrong, or null; null for nothing */
    readonly Lazy<string?>? Before;

    public Test(string Name, string Program, string[] Arguments, string Screen = "", string? Output = null, Func<string, string?>? Check = null, Lazy<string?>? Before = null)
    {
        this.Name = Name;
        this.Program = Program;
        this.Arguments = Arguments;
        this.Screen = Screen;
        this.Output = Output;
        this.Check = Check;
        this.Before = Before;
    }

    /** True for a test that opens no window, of which many run at once */
    public bool IsQuick => Screen == "";

    /** Runs the test. Gives what went wrong, or null */
    public string? Run()
    {
        if (Before?.Value is string Unready)
        {
            return Unready;
        }
        if (Output != null)
        {
            if (Directory.Exists(Output))
            {
                Directory.Delete(Output, true);
            }
            Directory.CreateDirectory(Output);
        }
        ProcessStartInfo Info = new(Program, Arguments);
        Info.RedirectStandardOutput = true;
        Info.RedirectStandardError = true;
        Info.StandardOutputEncoding = Encoding.UTF8;
        Info.StandardErrorEncoding = Encoding.UTF8;
        Info.WorkingDirectory = Output ?? Path.GetDirectoryName(Program)!;
        Info.Environment["MOON_COOKED_DATA"] = "";
        Info.Environment["SDL_AUDIO_DRIVER"] = "dummy";
        if (Screen != "")
        {
            Info.Environment["SDL_VIDEO_DRIVER"] = Screen;
        }
        StringBuilder Written = new();
        using Process Started = new();
        Started.StartInfo = Info;
        Started.OutputDataReceived += (_, Line) => Add(Written, Line.Data);
        Started.ErrorDataReceived += (_, Line) => Add(Written, Line.Data);
        Started.Start();
        Started.BeginOutputReadLine();
        Started.BeginErrorReadLine();
        if (!Started.WaitForExit(Longest))
        {
            Started.Kill(true);
            return $"{Written}\nIt did not end in {Longest.TotalMinutes} minutes.";
        }
        Started.WaitForExit();
        string Text = Written.ToString();
        if (Started.ExitCode != 0)
        {
            return $"{Text}\nIt ended with {Started.ExitCode}.";
        }
        string? Wrong = Check?.Invoke(Text);
        return Wrong == null ? null : $"{Text}\n{Wrong}";
    }

    /** Compares the report of an editor script with Baseline, when there is one */
    public static string? CompareReport(string ReportFile, string Baseline)
    {
        JsonObject Report = Read(ReportFile);
        string Saved = $"{Path.GetDirectoryName(ReportFile)}/Baseline.json".Replace('\\', '/');
        System.Text.Json.JsonSerializerOptions Options = new(System.Text.Json.JsonSerializerOptions.Default);
        Options.WriteIndented = true;
        File.WriteAllText(Saved, Report.ToJsonString(Options).Replace("\r", "") + "\n");
        if (!File.Exists(Baseline))
        {
            return null;
        }
        JsonObject Expected = Read(Baseline);
        if (JsonNode.DeepEquals(Report, Expected))
        {
            return null;
        }
        JsonArray Got = Report["lines"]?.AsArray() ?? [], Wanted = Expected["lines"]?.AsArray() ?? [];
        string Difference = Got.Count == Wanted.Count ? "the reports differ outside their lines"
            : $"the report has {Got.Count} lines, the baseline {Wanted.Count}";
        for (int Index = 0; Index < Math.Min(Got.Count, Wanted.Count); ++Index)
        {
            if (!JsonNode.DeepEquals(Got[Index], Wanted[Index]))
            {
                Difference = $"line {Index + 1} differs\nexpected: {Wanted[Index]!.ToJsonString()}\ngot:      {Got[Index]!.ToJsonString()}";
                break;
            }
        }
        return $"The report differs from {Baseline}: {Difference}\nTo accept the new one, copy {Saved} over the baseline.";
    }

    /** A report without the path of its command file, which each computer has elsewhere */
    static JsonObject Read(string Name)
    {
        JsonObject Report = JsonNode.Parse(File.ReadAllText(Name))!.AsObject();
        Report.Remove("file");
        return Report;
    }

    static void Add(StringBuilder Text, string? Line)
    {
        if (Line != null)
        {
            lock (Text)
            {
                Text.Append(Line).Append('\n');
            }
        }
    }
}
