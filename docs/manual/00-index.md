---
title: OTT documentation
description: Open Trading Tools: a manual set of command line and desktop tools for stocks, crypto and options, with virtual trading, scans, plans, alerts, review and taxes.
group: Start
---
OTT (Open Trading Tools) is one toolset, driven by hand, for **stocks, crypto and options**. It brings the scans and
plans of OSA (stocks), OCA (crypto) and OOA (options) to the command line (`ott`) and to the desktop (the OTT
windows), with **virtual trading** at realistic fills, broker **paper** trading, and **live** trading that stays
off until you turn it on, one broker and asset at a time, behind a risk gate. OTT is a manual trading platform:
every trade is made by a person who makes the decision.

**The main purpose of OTT** is to give a human trader the same tools the automated OSA, OCA and OOA platforms use,
so human trading can be compared with rule-based algorithmic bots and AI traders.

> **Note:** OTT is for data analysis, not financial advice. You decide and place every trade.

> **Beta:** this is the first public release, **2026.001-beta1**. Start with the virtual account and a paper
> account, keep live off until you know how OTT behaves, and report problems. Commands, settings and file formats
> can still change before 2026.001.

## Where to start

<div class="cards-grid">
<a href="install.html"><b>Install</b>The RPM, the Linux tarball, the Windows installer and zip, and building from source.</a>
<a href="quickstart.html"><b>Quick start</b>Ten minutes, offline: test data, a quote, an option chain, a virtual order.</a>
<a href="market-data.html"><b>Market data</b>Quotes, charts, screens and chains; the free sources and their limits.</a>
<a href="virtual-trading.html"><b>Virtual trading</b>Stocks, shorts, crypto, perps, options and margin, with no money at risk.</a>
<a href="scans-and-plans.html"><b>Scans and plans</b>Stocks and coins in play, swing and long hold plans, cones, patterns, news.</a>
<a href="manager-and-alerts.html"><b>Manager and alerts</b>Scheduled scans and watchers, alert rules, desktop, e-mail and text alerts.</a>
<a href="windows.html"><b>The windows</b>The launcher, the order ticket, charts, the chain, the scanner, the monitor.</a>
<a href="commands.html"><b>Command reference</b>Every <code>ott</code> command and option.</a>
</div>

## What OTT covers

| Area | What you get |
|---|---|
| Stocks | quotes, charts, gainers screens, watch lists, stocks in play (day trades, shorts, swings), swing and long hold plans, news ratings, forecast cones, candlestick and chart patterns |
| Crypto | coins in play, technicals, spot and perpetual futures (long and short, with leverage), the 24/7 clock |
| Options | OCC symbols, chains with IV and delta, Black-Scholes and binomial prices, Greeks, combos, an options plan for each underlying, Reg T and portfolio margin |
| Trading | the order ticket (virtual: market, limit, option stops; broker accounts add bracket, OCO and trailing orders), positions and P&L, round trips, the journal |
| Review | trade labels, a scoreboard, the day replay, the tax report, estimates, harvesting and wash sales |
| Automation | the process manager, scheduled scans, real time feeds, watchers, alert rules, alerts to the desktop, e-mail and phone |

## The three modes

| Mode | Money | How you get there |
|---|---|---|
| virtual | none: a ledger in your data folder, filled at realistic prices | the default for `ott order` and the order ticket |
| paper | none: the broker's own paper account | `ott broker ...` with a paper key in `ott keys` |
| live | real | off everywhere until you turn on one broker and asset in the settings; every order then passes the risk gate and asks first |

## How these pages work

- Press <kbd>/</kbd> to search every page. Arrow keys move through the results, <kbd>Enter</kbd> opens one.
- Each command block has a **Copy** button. Where Linux and Windows differ, the block has a tab for each; the tab
  you pick is remembered.
- An AI agent can help you build, set up and connect OTT: [AI agents](ai-agents.html).
- The examples are scripts in `docs/examples/` (a `.sh` and a `.ps1` for each). Each one makes a scratch data
  folder, runs, prints what you see on the page, and removes the folder. Nothing touches your own data.
