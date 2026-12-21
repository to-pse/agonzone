#!/usr/bin/env python3
# Copyright (C) 2026 Tobias Erichsen
# SPDX-License-Identifier: GPL-3.0-or-later
"""Compare two schema-1 MOS reports; print Markdown to stdout."""
import argparse
import csv
import re
import sys


CONFIG = ("game scene variant order leg seed seed_mode aspect renderer ack "
          "sound diag radius fade auto").split()
HASHES = "geometry_hash state_hash motion_hash gameplay_hash input_hash".split()
TEXT = set(CONFIG + "schema version build profile status reason".split())
METRICS = ("starts frames steps ticks fps fps_min fps_max lt15 lt20 lt25 ge25 "
           "longest_ticks slow_run gp_errors sim_ticks input_ticks geom_ticks "
           "geom_tx_ticks hud_ticks hud_tx_ticks fence_ticks admin_ticks report_ticks "
           "loop_ticks wait_ticks ready blocked audio_tx_ticks total_sum total_avg "
           "total_max geometry_sum geometry_avg geometry_max audio_sum audio_avg "
           "audio_max logical_sum logical_avg logical_max reduction_pct objects "
           "vertices lines direct resident fallback model_bytes model_vertices "
           "model_lines model_peak bg_bytes bg_logical init_ticks renderer_init_ticks "
           "renderer_upload_bytes sound_init_ticks sound_upload_bytes world_init_ticks "
           "cells base_ticks axis_ticks diag_ticks life_ticks base_max axis_max "
           "diag_max life_max").split()
REQUIRED = TEXT.union(METRICS, HASHES)


def load(path):
    rows = {}
    with open(path, newline="", encoding="utf-8-sig") as src:
        reader = csv.DictReader(src, strict=True)
        fields = reader.fieldnames or []
        missing = REQUIRED.difference(fields)
        if missing:
            raise ValueError(f"{path}: missing columns: {', '.join(sorted(missing))}")
        if len(set(fields)) != len(fields):
            raise ValueError(f"{path}: duplicate columns")
        for row in reader:
            where = f"{path}:{reader.line_num}"
            if None in row or None in row.values():
                raise ValueError(f"{where}: truncated or extra fields")
            if row["schema"] != "1":
                raise ValueError(f"{where}: unsupported schema {row['schema']!r}")
            # Before 0.1.64 only PCM effects existed. A present but empty
            # field in a new, audible window is not a legacy recording.
            audible = row["sound"] == "ON"
            row.setdefault("sound_mode", "PCM" if audible else "")
            if row["sound_mode"] not in (("PCM", "SYNTH") if audible else ("",)):
                raise ValueError(f"{where}: invalid sound_mode for sound={row['sound']!r}")
            if row["status"] not in ("OK", "ERR", "ABORTED"):
                raise ValueError(f"{where}: invalid status")
            if not all(row[c] for c in ("game", "profile", "scene", "version", "build")):
                raise ValueError(f"{where}: incomplete identification")
            for name in METRICS + HASHES + ["seed", "leg", "radius", "fade"]:
                value = row[name]
                if not value or (name == "seed" and value == "MIXED"):
                    continue
                pattern = r"-?[0-9]+(?:\.[0-9]+)?" if name in ("fps", "reduction_pct") else r"[0-9]+"
                if not re.fullmatch(pattern, value) or len(value) > 24:
                    raise ValueError(f"{where}: invalid {name}: {value!r}")
            if row["status"] == "OK" and not all(int(row[c] or 0) for c in ("frames", "ticks")):
                raise ValueError(f"{where}: OK without frames/ticks")
            key = tuple(row[c] for c in CONFIG)
            if key in rows:
                raise ValueError(f"{where}: ambiguous duplicate window {label(row)}")
            rows[key] = row
    if not rows:
        raise ValueError(f"{path}: no measurements")
    return rows


def label(row):
    parts = [row["scene"], row["variant"], row["renderer"] + "-" + row["ack"]]
    if row["leg"]:
        parts.append(row["order"] + "/" + row["leg"])
    if row["radius"]:
        parts.append(row["radius"] + ("F" if row["fade"] == "1" else ""))
    if row["seed"]:
        parts.append("#" + row["seed"])
    return " ".join(filter(None, parts)).replace("|", r"\|")


def metrics(row):
    # Compare like units even when the timed REF or PLAY frame count changes.
    frames, ticks = int(row["frames"]), int(row["ticks"])

    def per_frame(name, factor=1):
        return int(row[name]) * factor / frames if row[name] else None

    values = [120 * frames / ticks, ticks * 1000 / (120 * frames)]
    for channel in ("total", "geometry", "audio", "logical"):
        values.append(per_frame(channel + "_sum"))
    values.append(float(row["reduction_pct"]) if row["reduction_pct"] else None)
    for part in ("sim", "geom", "geom_tx", "wait"):
        values.append(per_frame(part + "_ticks", 1000 / 120))
    return values


def delta(a, b):
    if a is None or b is None:
        return "—"
    if a == b:
        return "0"
    change = b - a
    percent = f"{change / abs(a):+.1%}" if a else "n/a"
    return f"{change:+.3g} ({percent})"


def describe(row):
    return " ".join(row[k] for k in ("game", "build", "profile", "aspect"))


def compare(left, right, compare_sound=False):
    print(f"**A:** {describe(next(iter(left.values())))} → "
          f"**B:** {describe(next(iter(right.values())))} · Δ B−A (relative to A)")
    print("\n| Window | FPS | ms/frame | Total B/f | Geo B/f | Audio B/f | Logical B/f | "
          "Saved pp | Sim ms/f | Geo ms/f | TX geo ms/f | Wait ms/f | Check |")
    print("|" + "---|" * 13)
    warnings = []
    for side, rows in (("A", left), ("B", right)):
        first = next(iter(rows.values()))
        if first["game"] == "AGONZONE" and first["profile"] in ("quick", "full"):
            if not any(row["scene"] == "PLAY" for row in rows.values()):
                warnings.append(f"- **{side}**: incomplete suite (no PLAY)")
    for key in list(left) + [k for k in right if k not in left]:
        a, b = left.get(key), right.get(key)
        name = label(a or b)
        issues = []
        for side, row in (("A", a), ("B", b)):
            if row is None:
                present = a or b
                context = ", ".join(f"{c}={present[c]}" for c in
                                    ("aspect", "seed_mode", "sound", "diag", "auto") if present[c])
                issues.append(f"missing {side} / config ({context})")
            elif row["status"] != "OK":
                issues.append(f"{side}: {row['status']} {row['reason']}")
            elif int(row["gp_errors"] or 0):
                issues.append(f"{side}: GP errors")
        if "MIXED" in key:
            issues.append("mixed configuration")
        if a and b:
            if a["sound_mode"] != b["sound_mode"]:
                modes = f"{a['sound_mode']} → {b['sound_mode']}"
                if compare_sound:
                    name += f" ({modes})"
                else:
                    issues.append(f"sound_mode: {modes} (use --compare-sound to compare explicitly)")
            for field in HASHES + ["starts", "steps"]:
                # Ordinary sessions have no fixed work budget.
                if field in ("starts", "steps") and a["profile"] == "session":
                    continue
                if a[field] != b[field]:
                    issues.append(f"{field}: {a[field] or '—'} → {b[field] or '—'}")
            if a["scene"] == "PLAY" and a["game"] == "AGONZONE":
                if not a["gameplay_hash"] or not a["input_hash"]:
                    issues.append("missing PLAY hash")
                if a["steps"] != "3600" or b["steps"] != "3600":
                    issues.append("incomplete PLAY")
        if issues:
            warnings.append(f"- **{name}**: " + "; ".join(issues))
            cells = ["—"] * 11 + ["**!**"]
        else:
            cells = [delta(x, y) for x, y in zip(metrics(a), metrics(b))] + ["OK"]
        print("| " + " | ".join([name] + cells) + " |")
    if warnings:
        print("\n**Not comparable / invalid:**\n")
        print("\n".join(warnings))
    return int(bool(warnings))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compare-sound", action="store_true",
                        help="allow and label PCM/SYNTH differences in matching windows")
    parser.add_argument("baseline")
    parser.add_argument("optimized")
    args = parser.parse_args()
    try:
        return compare(load(args.baseline), load(args.optimized), args.compare_sound)
    except (OSError, ValueError, csv.Error) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    sys.exit(main())
