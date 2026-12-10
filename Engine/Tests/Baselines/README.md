# Baselines

Saved results that a change must leave as they are.

| Folder | What it holds |
| --- | --- |
| `EditorScripts/` | The report of each Sandbox editor command file, `Projects/Sandbox/Tests/Editor/<Name>.commands`, with its `file` path made relative to the repository |

Golden images live beside their project, in `Projects/<Project>/Tests/Golden/`, and their tests compare them on every run.

## Compare the editor reports

Run the command files, then compare each new report with its baseline, leaving out the `file` path:

```sh
ctest --test-dir Projects/Sandbox/Intermediate/Development -R SandboxEditor.Script
for Baseline in Engine/Tests/Baselines/EditorScripts/*.json; do
    Name=$(basename "$Baseline" .json)
    python3 -c 'import json, sys; a, b = (json.load(open(p)) for p in sys.argv[1:]); a.pop("file"); b.pop("file"); sys.exit(a != b)' \
        "$Baseline" "Projects/Sandbox/Intermediate/Development/EditorScripts/$Name/Report.json" || echo "Changed: $Name"
done
```

No output means every report matches. When a change means to alter a report, save the new one here in the same form: keys sorted, two-space indent, `file` relative.
