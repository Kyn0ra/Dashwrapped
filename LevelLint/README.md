# LevelLint

A small Geometry Dash editor utility for Geode 6.1.0 / Geometry Dash 2.2091 (Windows).

## What it does

Open the editor pause menu and press **LINT**. LevelLint scans the current editor object list and reports:

- Total objects scanned
- Number of unique object IDs
- Exact same-object-ID overlaps at the same position

The overlap report is deliberately conservative. Many overlaps are intentional, so it only reports them as possible duplicates. It never deletes, moves, or edits objects.

## Build

Build from this directory with the Geode CLI:

```sh
geode build
```

GitHub Actions builds the Windows package when files in this folder change. Download the LevelLint-Windows artifact from the Actions run.

## Scope

This is an early utility release. It does not claim to detect every broken trigger, unused group, or gameplay issue.
