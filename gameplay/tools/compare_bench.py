#!/usr/bin/env python3
# Copyright (C) 2026 Tobias Erichsen
# SPDX-License-Identifier: GPL-3.0-or-later
"""Compare AGONZONE schema-1 and schema-2 MOS reports; print Markdown to stdout."""
import argparse
import csv
import hashlib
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
# Exact AGONVEC check_bcsv.columns(False) header, including the final LF.
V2_HEADER = "22aeb7580e24adb095fa082b8222ff851ec2d1b3046384250e2223c19dfa7dc7"
PLATFORM = "platform emulator emulator_version host_os host_arch mos_version vdp_version hardware_id".split()


def normalize_v2(row, where, index, first):
    # check_bcsv.mapping(): preserve the actual profile separately from
    # az_profile, the schema-1 label shared by sound and motor.
    row.update({k[3:]: v for k, v in row.items() if k.startswith("az_") and k != "az_profile"})
    row.update(version=row["game_version"], aspect=row["aspect_render"], gameplay_hash=row["end_hash"])
    if row["row_index"] != str(index) or row["schema"] != "2" or row["game"] != "AGONZONE":
        raise ValueError(f"{where}: invalid schema, game or row sequence")
    if any(row[k] != v for k, v in first.items()):
        raise ValueError(f"{where}: inconsistent run identity")
    if row["build_profile"] != "development" or len(row["build_flags"]) > 768 or \
            row["platform"] not in ("", "hardware", "emulator") or \
            row["reference"] not in ("REFERENCE", "MODIFIED", "CUSTOM"):
        raise ValueError(f"{where}: invalid build or run metadata")
    if row["profile"] not in ("quick", "full", "motor", "sound") or \
            row["az_profile"] != ("sound" if row["profile"] == "motor" else row["profile"]):
        raise ValueError(f"{where}: inconsistent profile")
    for prefix in ("run_", ""):
        status = row[prefix+"status"]
        if status not in ("OK", "ERR", "ABORTED") or (status == "OK") == bool(row[prefix+"reason"]):
            raise ValueError(f"{where}: inconsistent {prefix}status/reason")
    if row["run_status"] == "OK" and row["status"] != "OK":
        raise ValueError(f"{where}: failed window in successful run")


def suite_plan(profile):
    """Expected chronological windows, including Full's extra radius pairs."""
    def pair(scene, renderer, reverse=False, radius="", fade=""):
        variants = ("OFF", "MOTOR" if profile == "motor" else "ON")
        if scene.startswith("WLD_"):
            variants = ("STATIC", "DYNAMIC")
            radius, fade = radius or "1500", fade or "0"
        elif scene in ("SUP", "MSL"):
            variants = ("TANK", "SUPER" if scene == "SUP" else "MISSILE")
        for i in range(2):
            yield (scene, variants[i ^ reverse], renderer, "reverse" if reverse else "forward",
                   str(i+1), radius, fade)

    if profile in ("sound", "motor"):
        yield from pair("SOUND", "FULL-P")
        return
    full = profile == "full"
    scenes = "SUP MSL UFO SOUND WLD_A WLD_B WLD_C SKY RADAR".split()
    for renderer in (["FULL-P", "FULL-R"] if full else ["FULL-P"]):
        yield ("REF", "", renderer, "", "", "", "")
        for scene in scenes if full else scenes[:7]:
            yield from pair(scene, renderer)
            if full:
                yield from pair(scene, renderer, True)
    if full:
        for radius in ("1200", "1400", "1500", "1600", "1888"):
            yield from pair("WLD_B", "FULL-P", False, radius, "1" if radius == "1500" else "0")
    yield ("PLAY", "", "FULL-P", "", "", "1500", "0")


def check_run(path, rows):
    first = next(iter(rows.values()))
    if first["schema"] == "2":
        if first["row_count"] != str(len(rows)):
            raise ValueError(f"{path}: incomplete or extra rows")
        if first["run_status"] == "OK":
            keys = "scene variant renderer order leg radius fade".split()
            if [tuple(r[k] for k in keys) for r in rows.values()] != list(suite_plan(first["profile"])):
                raise ValueError(f"{path}: unexpected suite plan")
    elif first["profile"] == "sound":
        # The second leg, not the filename or the OFF leg, identifies a motor pair.
        variants = {r["variant"] for r in rows.values() if r["scene"] == "SOUND"}
        kind = "motor" if variants == {"OFF", "MOTOR"} else "sound" if variants == {"OFF", "ON"} else "unknown"
        for row in rows.values():
            row["az_profile"] = row["profile"]
            row["profile"] = kind


def load(path):
    rows = {}
    with open(path, newline="", encoding="utf-8-sig") as src:
        header = src.readline()
        v2 = header.startswith("schema,row_index,")
        if v2:
            if hashlib.sha256(header.encode()).hexdigest() != V2_HEADER:
                raise ValueError(f"{path}: unexpected AGONZONE schema-2 header")
            for n, line in enumerate(src, 2):
                if len(line) > 4095 or not re.fullmatch(r"[a-zA-Z0-9._:+/@=;,-]+\n", line):
                    raise ValueError(f"{path}:{n}: invalid CSV line or missing final LF")
        src.seek(0)
        reader = csv.DictReader(src, strict=True)
        fields = reader.fieldnames or []
        missing = REQUIRED.difference(fields)
        if not v2 and missing:
            raise ValueError(f"{path}: missing columns: {', '.join(sorted(missing))}")
        if len(set(fields)) != len(fields):
            raise ValueError(f"{path}: duplicate columns")
        for row in reader:
            where = f"{path}:{reader.line_num}"
            if None in row or None in row.values():
                raise ValueError(f"{where}: truncated or extra fields")
            if v2:
                if not rows:
                    fixed = fields[2:fields.index("status")] + ["aspect_config", "aspect_origin"]
                    fixed += [k for k in fields if k.endswith("_req")]
                    first = {k: row[k] for k in fixed}
                normalize_v2(row, where, len(rows)+1, first)
            elif row["schema"] != "1":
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
    check_run(path, rows)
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
    identity = " ".join(row[k] for k in ("game", "build", "profile", "aspect"))
    details = [f"{k}={row[k]}" for k in ["build_id", *PLATFORM] if row.get(k)]
    return identity + " · " + (", ".join(details) or "provenance unknown")


def work_issue(r):
    s = r["scene"]
    if s == "SESSION":
        return
    play, ref = s == "PLAY", s == "REF"
    if not play and not ref and (r["steps"] != "1024" or r["frames"] != "256"):
        return "incomplete pair"
    if ref and (not r["geometry_hash"] or int(r["ticks"]) < 1200):
        return "incomplete REF"
    if not play and not ref and not r["state_hash"]:
        return "missing fixture signature"
    world = s.startswith("WLD_")
    if world and not r["geometry_hash"]:
        return "missing geometry signature"
    if (world or s in ("SUP", "MSL")) and not r["motion_hash"]:
        return "missing motion signature"
    if r["schema"] == "2":
        if not r["gp_errors"] or r["aspect"] not in ("4:3", "16:9"):
            return "missing GP count or projection"
        expected = dict(frame_basis="confirmed", tick_hz="120", fps_rule="nearest10",
                        aspect_render=r["aspect_config"], ack="D", az_signature_set="az_suite_v1",
                        highscore="OFF", diag="OFF", az_statistics="ON", az_report="OFF",
                        auto="FULL" if play else "OFF",
                        end_hash_kind="az_world_digest_v1" if play else "",
                        az_input="AUTOPILOT" if play else "FIXTURE",
                        window_rule="fixed_right" if play else "", window_ticks="120" if play else "",
                        step_budget="3600" if play else "" if ref else "1024",
                        az_warmup_ticks="360" if ref else "", az_target_ticks="1200" if ref else "")
        if play:
            expected.update(seed_mode="FIXED", seed=r["seed_req"] or "42")
            bins = sum(int(r[k]) for k in ("lt15", "lt20", "lt25", "ge25"))
            expected["window_count"] = str(bins)
            if bins != int(r["ticks"]) // 120:
                return "inconsistent PLAY windows"
        elif not ref:
            expected.update(az_warmup_frames="8", az_target_frames="256", az_steps_per_frame="4")
            if world and r["variant"] == "DYNAMIC":
                expected.update(seed_mode="FIXTURE", seed="42")
        for field, value in expected.items():
            if r[field] != value:
                return f"incompatible {field}"


def compare(left, right, compare_sound=False, same_platform=False):
    a0, b0 = (next(iter(rows.values())) for rows in (left, right))
    print(f"**A:** {describe(a0)} → **B:** {describe(b0)} · Δ B−A (relative to A)")
    for side, row in (("A", a0), ("B", b0)):
        if row.get("run_status", "OK") != "OK":
            print(f"\n**Not comparable:** {side} run {row['run_status']} {row['run_reason']}")
            return 1
    conflicts = [k for k in PLATFORM if a0.get(k) and b0.get(k) and a0[k] != b0[k]]
    if conflicts:
        print("\n**Not comparable:** conflicting " + ", ".join(conflicts))
        return 1
    if not (a0.get("platform") and b0.get("platform")):
        if not same_platform:
            print("\n**Platform unknown:** verify independently and use --same-platform to compare.")
            return 1
        print("\nPlatform match confirmed externally.")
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
            elif issue := work_issue(row):
                issues.append(f"{side}: {issue}")
        if "MIXED" in key:
            issues.append("mixed configuration")
        if a and b:
            if a["profile"] != b["profile"] or "unknown" in (a["profile"], b["profile"]):
                issues.append("different or unidentified profiles")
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
    parser.add_argument("--same-platform", action="store_true",
                        help="confirm a platform match independently when declarations are missing")
    parser.add_argument("baseline")
    parser.add_argument("optimized")
    args = parser.parse_args()
    try:
        return compare(load(args.baseline), load(args.optimized), args.compare_sound, args.same_platform)
    except (OSError, ValueError, csv.Error) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    sys.exit(main())
