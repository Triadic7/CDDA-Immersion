#!/usr/bin/env python3
"""Compare identical native test scenarios without silently accepting missing results."""
import json
import sys
from pathlib import Path


def read_metrics(path):
    rows = {}
    for line in Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
        if "NPC_BENCHMARK {" not in line:
            continue
        row = json.loads(line.split("NPC_BENCHMARK ", 1)[1])
        population = row["residents"]
        if population in rows:
            raise ValueError(f"Duplicate benchmark population in {path}: {population}")
        if row["wall_seconds"] <= 0 or row["live_turns"] <= 0 or row["seconds"] != 21600:
            raise ValueError(f"Invalid benchmark sample: {row}")
        rows[population] = row
    if set(rows) != {1, 5}:
        raise ValueError(f"Missing benchmark scenario in {path}: {list(rows)}")
    return rows


def compare(vanilla, immersion):
    output = [
        "| Residents | Vanilla seconds | Immersion seconds | Time per live turn ratio | Vanilla movers | Immersion movers | Vanilla tiles | Immersion tiles | Vanilla alive | Immersion alive | Vanilla collisions | Immersion collisions | Vanilla mission retained | Immersion mission retained |",
        "|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for n in sorted(vanilla):
        v, i = vanilla[n], immersion[n]
        ratio = (i["wall_seconds"] / i["live_turns"]) / (v["wall_seconds"] / v["live_turns"])
        output.append(
            f"| {n} | {v['wall_seconds']:.3f} | {i['wall_seconds']:.3f} | {ratio:.3f} | "
            f"{v['movers']} | {i['movers']} | {v['tiles']} | {i['tiles']} | {v['alive']} | {i['alive']} | "
            f"{v['collisions']} | {i['collisions']} | {v['mission_preserved']} | {i['mission_preserved']} |"
        )
    return "\n".join(output)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("usage: compare_npc_benchmarks.py vanilla.log immersion.log")
    print(compare(read_metrics(sys.argv[1]), read_metrics(sys.argv[2])))
