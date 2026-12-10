# The source tour

The portfolio's `/moon/` page walks a visitor through the engine's source. This folder makes its data.

| File | What it is |
|---|---|
| `Content.py` | The words: stops, routes, the map |
| `Tour.py` | Adds the code from the source and writes `tour.json` |

## It updates itself

On each push to `main`, `.github/workflows/Tour.yml` runs `Tour.py` and pushes the new `library/moon/tour.json` to the portfolio, which then rebuilds itself. Code and line numbers are always the real ones.

When a stop's code was renamed or moved, the page keeps the stop's last good excerpt and the run fails, so GitHub sends an email. The run's page lists:

- **Stops to fix**: point them at the new place in `Content.py`.
- **Stops whose code changed**: their text may need a word or two.

The tour is documentation for visitors, so it speaks of the engine only. Naming another engine or a sample project also fails the check.

Check before a push: `python3 Engine/Docs/Tour/Tour.py --check`

## Setting it up

The run pushes with a deploy key: its public half is a deploy key with write access on the portfolio's repository, its private half is this repository's secret `PORTFOLIO_DEPLOY_KEY`. Without the secret, the run only checks the stops.
