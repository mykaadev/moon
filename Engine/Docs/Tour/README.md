# The source tour

The portfolio's `/moon/` page walks a visitor through the engine's source. This folder makes its data.

| File | What it is |
|---|---|
| `Content.py` | The words: stops, routes, the map |
| `Reviewed.json` | The code each text was last read against |
| `Tour.py` | Adds the code from the source and writes `tour.json` |

## It updates itself

On each push to `main`, `.github/workflows/Tour.yml` runs `Tour.py` and pushes the new `library/moon/tour.json` to the portfolio, which then rebuilds itself. Code and line numbers are always the real ones.

The words are the one thing that cannot write itself. `Reviewed.json` holds a hash of the code each stop's text was last read against, so the check notices when code changes under its text:

1. `python3 Engine/Docs/Tour/Tour.py --check` names the stops to fix.
2. Read each one's code. Make its text in `Content.py` true, or point it at the code's new place.
3. `python3 Engine/Docs/Tour/Tour.py --reviewed <stop> <stop>` marks them as right.
4. Commit this folder together with the code.

If a change slips through, the page still updates (a stop whose code has moved keeps its last good excerpt), and the run on GitHub fails and names the stops.

The tour is documentation for visitors, so it speaks of the engine only. Naming another engine or a sample project also fails the check.

## Setting it up

The run pushes with a deploy key: its public half is a deploy key with write access on the portfolio's repository, its private half is this repository's secret `PORTFOLIO_DEPLOY_KEY`. Without the secret, the run only checks the stops.
