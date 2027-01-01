"""Compare paired linear flash readings, never write calibration to a device."""
import argparse
import csv
import json
import math
import statistics

TARGETS = {"TTL": 0, "1/128+0": 0, "1/128-1/3": -1/3,
           "1/128-2/3": -2/3, "1/256": -1}
FIELDS = ["series", "setting", "reference", "sample", "ambient", "miss"]


def analyze(stream):
    rows = csv.DictReader(stream)
    if rows.fieldnames != FIELDS:
        raise ValueError("expected columns " + ",".join(FIELDS))
    groups = {}
    for row in rows:
        name, setting = (row["series"] or "").strip(), row["setting"]
        if (None in row or None in row.values() or not name or setting not in TARGETS
                or row["miss"] not in ("0", "1")):
            raise ValueError(f"bad fields on line {rows.line_num}")
        values, misses = groups.setdefault((name, setting), ([], []))
        if row["miss"] == "1":
            misses.append(rows.line_num)
            continue
        ref, sample, ambient = (float(row[k]) for k in FIELDS[2:5])
        if not all(map(math.isfinite, (ref, sample, ambient))) or not 0 <= ambient < min(ref, sample):
            raise ValueError(f"invalid linear readings on line {rows.line_num}")
        values.append(math.log2(sample - ambient) - math.log2(ref - ambient))
    if not groups:
        raise ValueError("no measurements")
    results = []
    for (name, setting), (values, misses) in groups.items():
        result = dict(series=name, setting=setting, readings=len(values),
                      missed_lines=misses, target_ev=TARGETS[setting])
        if values:
            center = statistics.median(values)
            result.update(median_ev=center, error_ev=center-TARGETS[setting],
                          spread_ev=max(values)-min(values))
            if setting == "TTL" and len(values) >= 3 and not misses:
                offsets = [round(-3*v) for v in values]
                if len(set(offsets)) == 1 and abs(offsets[0]) <= 9:
                    result["candidate_thirds"] = offsets[0]
        results.append(result)
    return results


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv")
    args = parser.parse_args()
    try:
        with open(args.csv, encoding="utf-8-sig", newline="") as stream:
            print(json.dumps(analyze(stream), ensure_ascii=False, indent=2))
    except (ValueError, OSError, csv.Error) as error:
        parser.error(str(error))
