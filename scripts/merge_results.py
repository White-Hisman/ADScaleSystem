#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""AD 量表统一结果数据库 v1.0.0 · 离线答卷导出 / 合并 / 验收工具。

对应实践项目要求第 4、5 条：离线本地保存，上线后上传合并；多医院数据方便合并。

典型用法（各设备独立录入，汇总到一台总库）：
    # 1) 在设备 A / B 各自导出本机统一结果表答卷
    python scripts/merge_results.py export --db 本机库.sqlite --out 设备A.sql
    python scripts/merge_results.py export --db 本机库.sqlite --out 设备B.sql

    # 2) 在汇总机建总库并合并所有交换包（--init 自动安装 v1.0.0 两张表）
    python scripts/merge_results.py import --db 总库.sqlite --init --packages 设备A.sql 设备B.sql

    # 3) 用发布包 verify-sqlite.sql 验收总库（0 条问题行即通过）
    python scripts/merge_results.py verify --db 总库.sqlite

导出包本身是合法 SQLite 脚本，合并按 (hospital_id, response_id) 与 revision 判定，
只接受较新修订；同修订号明细不同时保留本地并报冲突，绝不静默覆盖。
"""

import argparse
import os
import sqlite3
import sys
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCHEMA_SQL = ROOT / "src" / "data" / "schema.sql"
SCALE_SCHEMA_SQL = ROOT / "src" / "data" / "scale_schema.sql"
VERIFY_SQL = ROOT / "scripts" / "verify-sqlite.sql"

SHEET_COLS = (
    "hospital_id", "response_id", "patient_id", "scale_code",
    "assessment_date", "revision",
)
DETAIL_COLS = (
    "hospital_id", "response_id", "field_code", "occurrence_key",
    "purpose", "value_type", "value", "answer_state", "option_code",
)


def q(text):
    """SQL 字符串字面量。"""
    if text is None:
        return "NULL"
    return "'" + str(text).replace("'", "''") + "'"


def split_statements(script):
    """按分号切分 SQL，跳过 -- 注释与字符串字面量中的分号。"""
    statements, cur = [], []
    in_quote = in_comment = False
    i, n = 0, len(script)
    while i < n:
        ch = script[i]
        if in_comment:
            if ch == "\n":
                in_comment = False
                cur.append(ch)
            i += 1
            continue
        if not in_quote and ch == "-" and i + 1 < n and script[i + 1] == "-":
            in_comment = True
            i += 2
            continue
        if ch == "'":
            if in_quote and i + 1 < n and script[i + 1] == "'":
                cur.append("''")
                i += 2
                continue
            in_quote = not in_quote
            cur.append(ch)
            i += 1
            continue
        if ch == ";" and not in_quote:
            stmt = "".join(cur).strip()
            if stmt:
                statements.append(stmt)
            cur = []
            i += 1
            continue
        cur.append(ch)
        i += 1
    tail = "".join(cur).strip()
    if tail:
        statements.append(tail)
    return statements


def split_values(tuple_text):
    """解析 VALUES (...) 中的列值列表，保留 NULL 与 '' 转义。"""
    values, cur, in_quote, has_token = [], [], False, False
    i, n = 0, len(tuple_text)
    while i < n:
        ch = tuple_text[i]
        if ch == "'":
            if in_quote and i + 1 < n and tuple_text[i + 1] == "'":
                cur.append("''")
                i += 2
                continue
            in_quote = not in_quote
            cur.append(ch)
            has_token = True
            i += 1
            continue
        if ch == "," and not in_quote:
            if has_token:
                values.append("".join(cur).strip())
            cur, has_token = [], False
            i += 1
            continue
        cur.append(ch)
        has_token = True
        i += 1
    if has_token:
        values.append("".join(cur).strip())
    out = []
    for val in values:
        if val.upper() == "NULL":
            out.append(None)
        elif len(val) >= 2 and val.startswith("'") and val.endswith("'"):
            out.append(val[1:-1].replace("''", "'"))
        else:
            out.append(val)
    return out


def connect(path, init=False, read_only=False):
    if init and not read_only:
        Path(path).parent.mkdir(parents=True, exist_ok=True)
        conn = sqlite3.connect(path)
        conn.execute("PRAGMA foreign_keys = ON")
        setup_db(conn)
        return conn
    if not os.path.exists(path):
        raise SystemExit(f"数据库不存在：{path}")
    conn = sqlite3.connect(path)
    conn.execute("PRAGMA foreign_keys = ON")
    return conn


def setup_db(conn):
    """按本项目的初始化脚本建表（幂等）；统一结果表只在两表均不存在时安装。"""
    for script in (SCHEMA_SQL, SCALE_SCHEMA_SQL):
        if not script.exists():
            raise SystemExit(f"找不到建表脚本：{script}")
        text = script.read_text(encoding="utf-8-sig")
        if script == SCALE_SCHEMA_SQL:
            exists = conn.execute(
                "SELECT COUNT(*) FROM sqlite_master WHERE type='table' "
                "AND name IN ('scale_response','scale_result')"
            ).fetchone()[0]
            if exists == 2:
                continue
            text = text.replace("BEGIN;", "").replace("COMMIT;", "")
        for stmt in split_statements(text):
            if stmt.upper().startswith("PRAGMA"):
                continue
            conn.execute(stmt)
    conn.commit()


def cmd_export(args):
    conn = connect(args.db)
    sql = (
        "SELECT s.hospital_id, s.response_id, s.patient_id, s.scale_code, "
        "       s.assessment_date, s.revision "
        "FROM scale_response s ORDER BY s.hospital_id, s.response_id"
    )
    params = []
    if args.hospital:
        sql = sql.replace(" ORDER BY", " WHERE s.hospital_id = ? ORDER BY")
        params.append(args.hospital)
    sheets = conn.execute(sql, params).fetchall()

    selected = set()
    if args.response:
        for item in args.response:
            if "|" not in item:
                raise SystemExit(f"--response 格式应为 hospital_id|response_id：{item}")
            selected.add(tuple(item.split("|", 1)))

    lines = [
        "-- AD 量表统一结果数据库 v1.0.0 答卷交换包",
        f"-- 导出自：{args.db}",
        f"-- 导出时间：{datetime.now().strftime('%Y-%m-%d %H:%M:%S')}",
        "-- 可直接用 sqlite3 导入空总库，或用管理端「导入并合并」按 revision 合并",
        "PRAGMA foreign_keys = ON;",
        "BEGIN;",
    ]
    total_details = 0
    exported = 0
    for sheet in sheets:
        key = (sheet[0], sheet[1])
        if selected and key not in selected:
            continue
        exported += 1
        lines.append(
            "DELETE FROM scale_response WHERE hospital_id = {} AND response_id = {};".format(
                q(sheet[0]), q(sheet[1])
            )
        )
        lines.append(
            "INSERT INTO scale_response ({}) VALUES ({});".format(
                ", ".join(SHEET_COLS), ", ".join(q(v) for v in sheet)
            )
        )
        details = conn.execute(
            "SELECT {} FROM scale_result WHERE hospital_id = ? AND response_id = ? "
            "ORDER BY field_code, occurrence_key".format(", ".join(DETAIL_COLS)),
            key,
        ).fetchall()
        for row in details:
            lines.append(
                "INSERT INTO scale_result ({}) VALUES ({});".format(
                    ", ".join(DETAIL_COLS), ", ".join(q(v) for v in row)
                )
            )
            total_details += 1
    lines.append("COMMIT;")
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    conn.close()
    print(f"已导出 {out}：答卷 {exported} 份，明细 {total_details} 条")


def parse_package(path):
    text = Path(path).read_text(encoding="utf-8-sig")
    sheets = []
    index = {}
    for line in text.splitlines():
        line = line.strip()
        is_sheet = line.upper().startswith("INSERT INTO SCALE_RESPONSE ")
        is_detail = line.upper().startswith("INSERT INTO SCALE_RESULT ")
        if not is_sheet and not is_detail:
            continue
        cols_start = line.find("(")
        cols_end = line.find(")", cols_start + 1)
        val_start = line.upper().find(" VALUES ", cols_start)
        val_open = line.find("(", val_start)
        val_close = line.rfind(")")
        if min(cols_start, cols_end, val_start, val_open, val_close) < 0:
            raise SystemExit(f"交换包格式错误：{path}\n{line[:160]}")
        cols = [c.strip().lower() for c in line[cols_start + 1:cols_end].split(",")]
        vals = split_values(line[val_open + 1:val_close])
        if len(cols) != len(vals):
            raise SystemExit(f"交换包列数与值数不一致：{path}\n{line[:160]}")
        row = dict(zip(cols, vals))
        if is_sheet:
            key = (row["hospital_id"], row["response_id"])
            if key in index:
                sheets.pop(index.pop(key))
            index[key] = len(sheets)
            sheets.append({"sheet": row, "details": []})
        else:
            key = (row["hospital_id"], row["response_id"])
            if key not in index:
                raise SystemExit(f"交换包明细引用了不存在的答卷：{key}")
            sheets[index[key]]["details"].append(row)
    if not sheets:
        raise SystemExit(f"交换包中没有答卷 INSERT 语句：{path}")
    return sheets


def signature(details):
    return sorted(
        tuple(d.get(c) for c in ("field_code", "occurrence_key", "purpose", "value_type",
                                "value", "answer_state", "option_code"))
        for d in details
    )


def cmd_import(args):
    conn = connect(args.db, init=args.init)
    stats = {"added": 0, "updated": 0, "unchanged": 0, "conflict": 0}
    notes = []
    for path in args.packages:
        try:
            packages = parse_package(path)
            conn.execute("BEGIN")
            for pkg in packages:
                s = pkg["sheet"]
                key = (s["hospital_id"], s["response_id"])
                rev = int(s["revision"])
                local = conn.execute(
                    "SELECT revision FROM scale_response WHERE hospital_id = ? AND response_id = ?",
                    key,
                ).fetchone()
                if local is None:
                    conn.execute(
                        "INSERT INTO scale_response ({}) VALUES ({})".format(
                            ", ".join(SHEET_COLS), ", ".join("?" for _ in SHEET_COLS)
                        ),
                        tuple(s[c] for c in SHEET_COLS),
                    )
                    insert_details(conn, key, pkg["details"])
                    stats["added"] += 1
                    continue
                local_rev = int(local[0])
                if rev > local_rev:
                    conn.execute(
                        "DELETE FROM scale_response WHERE hospital_id = ? AND response_id = ?", key
                    )
                    conn.execute(
                        "INSERT INTO scale_response ({}) VALUES ({})".format(
                            ", ".join(SHEET_COLS), ", ".join("?" for _ in SHEET_COLS)
                        ),
                        tuple(s[c] for c in SHEET_COLS),
                    )
                    insert_details(conn, key, pkg["details"])
                    stats["updated"] += 1
                elif rev < local_rev:
                    stats["unchanged"] += 1
                    notes.append(f"跳过较旧版本：{key[0]}|{key[1]}（导入 r{rev} < 本地 r{local_rev}）")
                else:
                    local_details = [
                        dict(zip(DETAIL_COLS, row))
                        for row in conn.execute(
                            "SELECT {} FROM scale_result WHERE hospital_id = ? AND response_id = ? "
                            "ORDER BY field_code, occurrence_key".format(", ".join(DETAIL_COLS)),
                            key,
                        ).fetchall()
                    ]
                    if signature(local_details) == signature(pkg["details"]):
                        stats["unchanged"] += 1
                    else:
                        stats["conflict"] += 1
                        notes.append(f"冲突（保留本地）：{key[0]}|{key[1]}，修订号同为 r{local_rev}")
            conn.commit()
        except Exception as exc:
            conn.rollback()
            conn.close()
            raise SystemExit(f"合并失败（已回滚 {path}）：{exc}")
        print(f"已合并 {path}")
    conn.close()
    print(
        "合并结果：新增 {} / 更新 {} / 无变化 {} / 冲突 {}".format(
            stats["added"], stats["updated"], stats["unchanged"], stats["conflict"]
        )
    )
    for note in notes:
        print("  " + note)
    print("建议接着运行：python scripts/merge_results.py verify --db " + args.db)


def insert_details(conn, key, details):
    sql = "INSERT INTO scale_result ({}) VALUES ({})".format(
        ", ".join(DETAIL_COLS), ", ".join("?" for _ in DETAIL_COLS)
    )
    conn.executemany(sql, [tuple(d.get(c) for c in DETAIL_COLS) for d in details])


def cmd_verify(args):
    if not VERIFY_SQL.exists():
        raise SystemExit(f"找不到验收脚本：{VERIFY_SQL}")
    # 发布包要求：独立连接执行验收，执行完关闭连接（临时表随连接销毁）。
    conn = sqlite3.connect(args.db)
    conn.execute("PRAGMA foreign_keys = ON")
    issues = []
    try:
        for stmt in split_statements(VERIFY_SQL.read_text(encoding="utf-8-sig")):
            cur = conn.execute(stmt)
            if cur.description is not None:
                issues.extend(cur.fetchall())
    finally:
        conn.close()
    if not issues:
        print("验收通过：v1.0.0 verify-sqlite.sql 共 0 条问题行。")
        return 0
    print(f"验收发现 {len(issues)} 条问题行（前 50 条）：")
    for row in issues[:50]:
        print("  " + " | ".join("" if v is None else str(v) for v in row))
    return 1


def main():
    if hasattr(sys.stdout, "reconfigure"):
        try:
            sys.stdout.reconfigure(encoding="utf-8")
        except Exception:
            pass
    parser = argparse.ArgumentParser(description="AD 量表统一结果数据库 v1.0.0 答卷交换工具")
    sub = parser.add_subparsers(dest="command", required=True)

    p_export = sub.add_parser("export", help="导出本机统一结果表答卷为交换包")
    p_export.add_argument("--db", required=True, help="本机 SQLite 库路径")
    p_export.add_argument("--out", required=True, help="输出 .sql 交换包路径")
    p_export.add_argument("--hospital", help="只导出指定 hospital_id")
    p_export.add_argument("--response", action="append",
                          help="只导出指定答卷 hospital_id|response_id，可重复")
    p_export.set_defaults(func=cmd_export)

    p_import = sub.add_parser("import", help="合并一个或多个交换包到总库")
    p_import.add_argument("--db", required=True, help="总库 SQLite 路径")
    p_import.add_argument("--packages", nargs="+", required=True, help="交换包 .sql 列表")
    p_import.add_argument("--init", action="store_true", help="总库未建表时自动安装 v1.0.0 表")
    p_import.set_defaults(func=cmd_import)

    p_verify = sub.add_parser("verify", help="用 verify-sqlite.sql 验收总库")
    p_verify.add_argument("--db", required=True, help="要验收的 SQLite 库路径")
    p_verify.set_defaults(func=cmd_verify)

    args = parser.parse_args()
    result = args.func(args)
    return result if isinstance(result, int) else 0


if __name__ == "__main__":
    sys.exit(main())
