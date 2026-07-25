# tbr

A C++ utility that opens today's Bible reading plan in the browser (via `bv`) and launches the daily YouTube video search (via `day -a`).

## Building

**macOS / Linux:**
```bash
g++ -std=c++11 -o tbr tbr.cpp
```

**Windows (MSVC):**
```bat
cl /EHsc /std:c++17 /utf-8 tbr.cpp /Fe:tbr.exe
```

## Usage

```bash
tbr                  # today's reading
tbr -1               # yesterday
tbr 3                # 3 days from today
tbr +3               # same as above
tbr 5/19/2026        # specific date (mm/dd/yyyy)

tbr -e               # open on ESV.org (default)
tbr -g               # open on BibleGateway.com
tbr -g=NKJV          # open on BibleGateway with a specific version
tbr -w               # open in the White Field Studios Bible Reader
tbr -w=BSB           # open in the WFS reader with a specific version
tbr -1 -g=NKJV       # combine date offset and version
tbr -n               # today's reading, no YouTube
tbr -1 -n            # yesterday, no YouTube
```

## Options

| Argument | Description |
|----------|-------------|
| *(none)* | Use today's date |
| `N` or `+N` | N days ahead of today |
| `-N` | N days before today |
| `mm/dd/yyyy` | Specific date |
| `-e` | Open on ESV.org |
| `-g` | Open on BibleGateway.com |
| `-g=VERSION` | Open on BibleGateway with a specific version (e.g. `NKJV`, `NIV`, `ESV`) |
| `-w` | Open in the White Field Studios Bible Reader |
| `-w=VERSION` | Open in the WFS reader with a specific version (`KJV`, `BSB`, `WEB`, `RV1909`) |
| `-n`, `--no-youtube` | Skip opening YouTube |
| `-y`, `--youtube` | Open YouTube (overrides `youtube = no` in config) |
| `--showconfig` | Print current effective settings and exit |
| `--saveconfig` | Save current settings to `~/.verselumen [tbr]` |
| `setup` | Interactive setup wizard |

All flags and the date/offset can appear in any order. Flags override config values, and `--saveconfig` captures the effective state after all flags are applied — so `tbr -g=NKJV --saveconfig` saves BibleGateway + NKJV as your new defaults.

## Setup wizard

Run `tbr setup` for a guided configuration. It shows current values as defaults (just press Enter to keep them), displays a summary, and asks for confirmation before writing. The version question adapts to the destination you pick — BibleGateway codes for `g`, reader versions for `w`, and it is skipped for `e`:

```
tbr setup — configure your Bible reading preferences
-----------------------------------------------------

Where should your daily reading open?
  e = ESV.org
  g = BibleGateway.com
  w = White Field Studios Bible Reader
  [g]:

Bible version for BibleGateway.com:
  Common codes: KJV, NKJV, NIV, ESV, NLT, CSB, NASB
  Tip: on BibleGateway.com open the version dropdown — the code
  to enter here is shown in parentheses next to the version name.
  [NKJV]:

Open YouTube for the daily Bible video search?
  [Y/n]:

Settings to save:
  open          = g (BibleGateway.com)
  bibleversion  = NKJV
  youtube       = yes

Save to ~/.verselumen? [Y/n]:
```

## Config file (.verselumen)

Set your preferred defaults in `~/.verselumen` under a `[tbr]` section so you don't have to pass flags every time. Command-line flags override the config for that run.

```ini
[tbr]
open = g
bibleversion = NKJV
readerversion = kjv
youtube = no
```

| Key | Values | Default |
|-----|--------|---------|
| `open` | `e` (ESV.org), `g` (BibleGateway), or `w` (White Field Studios Bible Reader) | `e` |
| `bibleversion` | Any version code BibleGateway supports (e.g. `NKJV`, `NIV`, `ESV`) | *(none)* |
| `readerversion` | Version for the WFS reader: `kjv`, `bsb`, `web`, `rv1909` | `kjv` |
| `readerurl` | Override the WFS reader address (useful for a local copy) | `https://whitefieldstudios.com/biblestudy/reader.html` |
| `youtube` | `yes` (default) or `no` to skip YouTube by default | `yes` |

## How it works

`tbr` resolves the argument to a day number (1–365) and passes it to both `bv -d=N` (opens the reading in a browser) and `day -d=N -a` (opens YouTube in the browser configured by `browser=` in `.verselumen`). With no argument it uses today's day number.

With `-w` (or `open = w`) the reading opens in the [White Field Studios Bible Reader](https://whitefieldstudios.com/biblestudy/reader.html) instead. `tbr` asks `bv -d=N --refonly` for the day's reference, then opens the reader at `reader.html?ver=VERSION&ref=REFERENCE` in the browser set by `browser=` in `.verselumen`. Because the reference comes from `bv`, the reading plan follows the `plan` setting in the `[bv]` section.

## Dependencies

- [`bv`](bv.md) — Bible verse lookup
- [`day`](day.md) — day-of-year utility with YouTube integration
