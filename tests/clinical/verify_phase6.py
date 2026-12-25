"""核对 ClinicalIntegrationSelfTest --phase6 的虚构样例库，输出不含患者数据的字段表。"""
import argparse
import csv
import json
import sqlite3
from collections import defaultdict
from contextlib import closing
from datetime import date
from pathlib import Path

from verify_clinical import ROOT, SCALES, load, verify


def require(ok, location):
    if not ok:
        raise ValueError(f"第六阶段样例不符 {location}")


def index(path):
    rows = [r for r in load(path) if r["scale_code"] in SCALES]
    result = {(r["scale_code"], r["field_code"]): r for r in rows}
    require(len(result) == len(rows) == 260, path.name)
    return result


def check_value(row, field):
    key = (row["scale_code"], row["field_code"])
    require(row["occurrence_key"] == "default", key)
    require(all(row[c] == field[c] for c in ("purpose", "value_type")), key)
    state, value, code = row["answer_state"], row["value"], row["option_code"]
    options = {o[0]: o[2] for o in json.loads(field["options"] or "[]")}
    if state != "answered":
        require(value is None, key)
        if options:
            require(code in options and options[code] == state, key)
        else:
            require(code is None and state in ("na", "blank"), key)
        return None
    require(code is None and value is not None, key)
    v = json.loads(value)
    kind = field["value_type"]
    if kind == "number":
        require(type(v) in (int, float), key)
        for bound, sign in (("minimum", 1), ("maximum", -1)):
            if field[bound]:
                require(sign * v >= sign * float(field[bound]), key)
        if field["decimals"]:
            require(round(v, int(field["decimals"])) == v, key)
    elif kind == "choice":
        require(isinstance(v, str) and v in options and options[v] is None, key)
    elif kind == "choices":
        require(isinstance(v, list) and v and all(x in options for x in v), key)
        require(len(v) == 1 or not set(v).intersection(json.loads(field["exclusive"] or "[]")), key)
    elif kind == "date":
        require(date.fromisoformat(v).isoformat() == v, key)
    else:
        require(kind == "text" and isinstance(v, str), key)
    return v


def check_cases(db, fields):
    cases = json.loads((ROOT / "tests/data/scdq9_cases.json").read_text(encoding="utf-8-sig"))
    scd = {c["id"]: c for c in cases["cases"]}
    seen = []
    states = defaultdict(list)
    db.row_factory = sqlite3.Row
    for response in db.execute("SELECT * FROM scale_response"):
        scale = response["scale_code"]
        values = {}
        for row in db.execute("""
                SELECT scale_code, r.* FROM scale_response JOIN scale_result r
                USING(hospital_id, response_id) WHERE hospital_id=? AND response_id=?""",
                (response["hospital_id"], response["response_id"])):
            code = row["field_code"]
            key = scale, code
            require(code not in values, key)
            values[code] = check_value(row, fields[key])
            states[key].append(row["answer_state"])

        if scale == "scd_q9" and response["hospital_id"] == "HOSP-DEMO-001":
            standard = response["patient_id"] == "PT-DEMO-0001"
            case = scd["SCD-03" if standard else "SCD-02"]
            require(response["assessment_date"] == ("2026-01-15" if standard else "2026-01-16"), case["id"])
            expected = {f"q{i}": case["answers"][f"SCD_Q9_{i}"] for i in range(1, 10)}
            expected["total"] = case["expect"]["total"]
            require(values == expected, case["id"])
            seen.append(case["id"])
        if scale == "structured_interview":
            require(values["patient_memory.months"] == 0, "有效 0")
            if response["patient_id"] == "PT-DEMO-0001":
                require(values["informant_status"] == "no_informant", "无知情者")
                require([k for k in values if k.startswith("informant_")] == ["informant_status"], "隐藏追问")
                seen.append("无知情者")
        if scale == "baseline_profile":
            require(values["a9_2"] == ["6"], "A9.2 互斥选项")
            for prefix in ("b2_2", "b2_4"):
                require([values[prefix + suffix] for suffix in (".systolic", ".diastolic")] == [120, 80], prefix)
        if scale == "gds15":
            scores = [int(values[f"q{i}"] == ("0" if i in (1, 5, 7, 11, 13) else "1")) for i in range(1, 16)]
            require([values[f"q{i}_score"] for i in range(1, 16)] == scores, "GDS 逐题评分")
            require(sum(scores) == values["total"], "GDS 总分")

    require(sorted(seen) == ["SCD-02", "SCD-03", "无知情者"], "联调病例")
    require(states["exam_diagnosis", "g1"] == ["not_checked"], "G1 未查")
    require(states["structured_interview", "patient_language.months"] == ["na"] * 2, "不适用")
    require(states["structured_interview", "patient_attention.months"] == ["blank"] * 2, "明确空缺")
    require(len(states) == 260 and sum(map(len, states.values())) == 338, "字段覆盖")
    return states


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("database", type=Path)
    parser.add_argument("package", type=Path)
    parser.add_argument("--checklist", type=Path, help="新建核对表，不覆盖已有文件")
    args = parser.parse_args()
    verify(args.database, args.package)
    fields = index(args.package / "fields.csv")
    mapping = index(ROOT / "resources/dict/field_mapping.csv")
    for key, f in fields.items():
        m = mapping[key]
        require(m["field_label"] == f["label"] and m["scale_title"] == f["title"], key)
        require(m["occurrence_rule"] == "单实例：occurrence_key 取 default", key)
    with closing(sqlite3.connect(args.database.resolve().as_uri() + "?mode=ro", uri=True)) as db:
        states = check_cases(db, fields)
    if args.checklist:
        columns = "scale_code field_code label source_page source_no core purpose value_type unit minimum maximum decimals allow_empty exclusive options levels".split()
        with args.checklist.open("x", newline="", encoding="utf-8-sig") as out:
            writer = csv.writer(out, lineterminator="\n")
            writer.writerow(columns + ["internal_code", "internal_label", "occurrence_key", "样例明细数", "样例状态", "字段及存储检查"])
            for key, f in fields.items():
                m = mapping[key]
                writer.writerow([f[c] for c in columns] + [m["internal_code"], m["internal_label"],
                                "default", len(states[key]), "|".join(sorted(set(states[key]))), "通过"])
    print("PASS phase6 SCD-02=0 SCD-03=4.5 GDS BP missing-states hidden-fields")


if __name__ == "__main__":
    main()
