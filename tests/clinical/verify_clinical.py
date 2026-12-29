"""Run after ClinicalIntegrationSelfTest exits. Never opens a production connection for writing."""
import argparse
import csv
from pathlib import Path
import sqlite3

ROOT = Path(__file__).resolve().parents[2]
SCALES = {"baseline_profile", "present_illness", "structured_interview", "exam_diagnosis",
          "scd_q9", "hamd17", "hama14", "gds15", "scenario"}


def load(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.DictReader(stream))


def verify(database, package):
    fields = load(package / "fields.csv")
    if fields != load(ROOT / "resources/dict/fields.csv"):
        raise ValueError("仓库 fields.csv 与发布包不一致")
    expected = {(r["scale_code"], r["field_code"]): r for r in fields if r["scale_code"] in SCALES}
    mapped = set()
    for row in load(ROOT / "resources/dict/field_mapping.csv"):
        if row["scale_code"] not in SCALES:
            continue
        key = row["scale_code"], row["field_code"]
        if key in mapped or not row["internal_code"].strip() or not row["internal_label"].strip():
            raise ValueError(f"映射重复或不完整 {key}")
        for column in ("core", "purpose", "value_type"):
            if row[column] != expected[key][column]:
                raise ValueError(f"映射与字典不符 {key} {column}")
        mapped.add(key)
    if mapped != set(expected):
        raise ValueError(f"映射缺项 {set(expected) - mapped}")

    # 独立只读连接允许验收脚本创建临时表，不改动样例库。
    db = sqlite3.connect(database.resolve().as_uri() + "?mode=ro", uri=True, isolation_level=None)
    try:
        db.execute("PRAGMA foreign_keys=ON")
        coverage = db.execute(
            "SELECT scale_code,field_code FROM scale_response JOIN scale_result USING(hospital_id,response_id)"
        ).fetchall()
        missing = mapped - set(coverage)
        if missing:
            raise ValueError(f"自测写入未覆盖 {missing}")
        count = db.execute("SELECT COUNT(*) FROM scale_response").fetchone()[0]
        print(f"RESPONSES={count} DETAILS={len(coverage)} D_FIELDS={len(mapped)}")
        statement = ""
        queries = issues = 0
        for line in (package / "verify-sqlite.sql").read_text(encoding="utf-8-sig").splitlines(True):
            statement += line
            if not sqlite3.complete_statement(statement):
                continue
            cursor = db.execute(statement)
            statement = ""
            if cursor.description:
                queries += 1
                for row in cursor:
                    issues += 1
                    print("ISSUE", row[0])
        print(f"CHECKS={queries} ISSUE_ROWS={issues}")
        if issues or queries != 9 or statement.strip():
            raise ValueError("v1.0.0 验收未通过或脚本未完整执行")
    finally:
        db.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="D 侧映射与临床样例独立连接验收")
    parser.add_argument("database", type=Path)
    parser.add_argument("package", type=Path)
    args = parser.parse_args()
    verify(args.database, args.package)
