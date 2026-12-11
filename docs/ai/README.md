# ai

Task guides for an AI agent that assists a person with OTT. Start with [../../AGENTS.md](../../AGENTS.md): its
rules apply to every guide. Each guide gives the commands in order, what each one changes, and how to check that it
worked. [../../llms-full.txt](../../llms-full.txt) holds AGENTS.md and these guides in one file
(`python3 automate/docs/build_llms.py` writes it; the docs check fails when it is stale).

| | |
|---|---|
| Status | being built (phase 8) |
| Language | Markdown |
| Runs from | read by AI agents (and people); bundled with every package in share/ott/docs/ai |

## Files

| File | What it is for |
|---|---|
| building.md | tools, the CMake build on Linux and Windows, the tests, the packages |
| setup.md | install, the data folder, first run with no keys, the launcher, the process manager at log on |
| data-connections.md | the free sources and their limits, keys through `ott keys`, a drsecrets copy, real time feeds, sharing a node with OSA / OCA / OOA, standalone |
| brokers.md | broker paper accounts (Alpaca first), the risk gate, the switches; what an agent may and may not do |
| testing-and-upgrades.md | the suites, the docs check, scratch folders, updating an install, DataReel upgrades |
| troubleshooting.md | read-only checks, problems by area, when to stop and ask |
