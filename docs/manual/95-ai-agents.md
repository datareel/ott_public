---
title: AI agents
description: The files that let an AI agent help you build, install, set up and connect OTT - AGENTS.md, the task guides and llms.txt - and the rules every agent follows.
group: Reference
---
OTT ships a set of files written for AI agents, the coding assistants and command line agents that read a project's
instructions before they work. With them an agent can help you build OTT, install it, set up the data folder,
connect the market data sources and real time feeds, set up the process manager and alerts, connect a broker's paper
account, run the tests and track down a problem, the same way on Linux and Windows.

> **Note:** An agent assists; you approve every step that changes something. Review your organization's AI usage
> policies and use only approved AI tools.

## The files

| File | What it is |
|---|---|
| `AGENTS.md` | the rules for any agent, what is where in the source, the shortest path, how to change the code |
| `docs/ai/building.md` | tools, the CMake build on Linux and Windows, the tests, the packages |
| `docs/ai/setup.md` | install, the data folder, a first run with no keys, the launcher, the process manager |
| `docs/ai/data-connections.md` | the free sources and their limits, keys through `ott keys`, a drsecrets copy, real time feeds, a computer shared with OSA, OCA or OOA, standalone |
| `docs/ai/brokers.md` | paper trading at Alpaca first, the risk gate, the switches, and what an agent may and may not do |
| `docs/ai/testing-and-upgrades.md` | the test suites, the docs check, updating an install, DataReel upgrades |
| `docs/ai/troubleshooting.md` | read-only checks, problems by area, when an agent must stop and ask |
| `llms.txt` | the index an agent reads first (the [llms.txt](https://llmstxt.org/) format) |
| `llms-full.txt` | `AGENTS.md` and every guide in one file, for agents that read one file |

Agents that look for their own instruction file find one next to `AGENTS.md` that imports it, so every agent reads
the same rules.

## Where they are

| Where | Path |
|---|---|
| the source | the top folder (`AGENTS.md`, `llms.txt`, `llms-full.txt`) and `docs/ai/` |
| an installed package | `share/ott/` (`AGENTS.md`, `llms.txt`, `llms-full.txt`) and `share/ott/docs/ai/`, next to the manual: `/opt/ott/share/ott/` (RPM and tarball), `%LOCALAPPDATA%\Programs\OTT\share\ott\` (Windows) |
| the website | https://ocacore.com/tools/docs/llms.txt (the manual's pages) and https://ocacore.com/tools/docs/llms-full.txt |

Point your agent at the source folder or the installed `share/ott` folder, and ask it, for example, to build OTT and run
the tests, to set up the Alpaca paper account, or to find out why a source is skipped.

## The rules every agent follows

The full list is in `AGENTS.md`. The ones that protect you:

- You approve every step that changes something: installing packages, writing settings, adding scheduled jobs,
  storing a key, turning on a switch. Read-only checks may run without asking.
- An agent never reads, prints, logs or sends a key. Keys go into OTT's encrypted key database through
  `ott keys set NAME`, which **you** run and type into ([API keys](keys.html)).
- An agent never places, changes or cancels an order at a broker on its own. It may preview one
  (`ott broker order ... --preview`); sending is your call, order by order. It tests order logic with virtual orders
  in a scratch data folder.
- OTT is a manual trading platform: every trade is made by you. An agent may help set up live trading, but you type
  the live key, turn the live switch on, type its confirmation and send every live order. Loosening the risk limits
  is yours alone ([Brokers](brokers.html#a-manual-trading-platform)). Your own scripted, rule-based trading is
  allowed live (it is not AI); an agent may help write such a script but never runs it: you do.
- Tests use a scratch data folder, never your `~/ott_data`; OTT never writes into OSA's, OCA's or OOA's data.
- Network checks are read only and polite, within each source's limits, and an agent does not pretend to be a web
  browser. Alpaca allows one market data stream per account, so an agent asks before starting one.
- No real alert, text or e-mail is sent while testing.

> **Warning:** An agent can be wrong. Check what it proposes before you approve it, above all anything that touches
> keys, money or a broker account. OTT is for data analysis, not financial advice.

## Keeping them current

The docs check in the test suite fails when `llms-full.txt` is older than `AGENTS.md` or a guide, or when a link in
them points at a missing file. After an edit:

```console
$ python3 automate/docs/build_llms.py
wrote llms-full.txt (498 lines)
```
