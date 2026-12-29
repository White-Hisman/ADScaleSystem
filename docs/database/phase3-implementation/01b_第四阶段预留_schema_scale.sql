-- =============================================================================
-- 量表字典与作答表（第四阶段启用，第三阶段先建基础表时可不执行本脚本）
-- 配套：03_第二阶段_数据字典.md 第三节量表编码总表
-- =============================================================================

PRAGMA foreign_keys = ON;

-- 量表定义表
CREATE TABLE IF NOT EXISTS t_scale_def (
    scale_code      TEXT PRIMARY KEY,          -- 量表编码，如 MMSE
    scale_name      TEXT    NOT NULL,           -- 量表中文名
    category        TEXT,                       -- 分类：临床资料/情绪/认知/功能/睡眠/行为精神
    respondent_type INTEGER,                     -- 1 本人 2 知情者 3 评定者 4 本人+知情者
    description     TEXT,
    score_type      TEXT,                       -- SUM/AVG/PRODUCT/GLOBAL/TIMER/RAW
    full_score      REAL,                        -- 满分（可空）
    version         TEXT,                        -- 量表版本
    sort_order      INTEGER NOT NULL DEFAULT 0,
    enabled         INTEGER NOT NULL DEFAULT 1
);

-- 条目定义表
CREATE TABLE IF NOT EXISTS t_item_def (
    item_id          INTEGER PRIMARY KEY AUTOINCREMENT,
    scale_code       TEXT    NOT NULL,
    item_code        TEXT    NOT NULL UNIQUE,   -- 如 MMSE_2_14
    item_no          TEXT,                       -- 原题号
    item_name        TEXT,                       -- 题干
    item_type        TEXT    NOT NULL,          -- 见字典 4.9
    options_json     TEXT,                       -- 选项数组 JSON：[{code,label,score}]
    parent_item_code TEXT,                       -- 条件父条目
    condition_expr   TEXT,                       -- 触发规则，如 parent=1
    score_direction  INTEGER NOT NULL DEFAULT 1, -- 1 正序 -1 反序（GDS 用）
    sort_order       INTEGER NOT NULL DEFAULT 0,
    remark           TEXT,
    FOREIGN KEY (scale_code) REFERENCES t_scale_def(scale_code)
);

CREATE INDEX IF NOT EXISTS idx_item_scale ON t_item_def(scale_code);

-- 量表作答记录表
CREATE TABLE IF NOT EXISTS t_scale_record (
    record_id        INTEGER PRIMARY KEY AUTOINCREMENT,
    record_uuid      TEXT    NOT NULL UNIQUE,
    visit_id         INTEGER NOT NULL,
    scale_code       TEXT    NOT NULL,
    respondent_role  INTEGER,                    -- 实际填写角色
    informant_relation INTEGER,
    status           INTEGER NOT NULL DEFAULT 0, -- 0 草稿 1 已提交 2 已上传 3 已合并
    started_at       TEXT,
    submitted_at     TEXT,
    total_score      REAL,                        -- 总分（冗余，可重算）
    score_detail_json TEXT,                      -- 分项分，如 CDR 六域、PSQI 七成分
    scale_version    TEXT,
    device_id        TEXT,
    remark           TEXT,
    row_version      INTEGER NOT NULL DEFAULT 1,
    sync_status      INTEGER NOT NULL DEFAULT 0,
    created_at       TEXT    NOT NULL,
    updated_at       TEXT    NOT NULL,
    FOREIGN KEY (visit_id)  REFERENCES t_visit(visit_id),
    FOREIGN KEY (scale_code) REFERENCES t_scale_def(scale_code)
);

CREATE INDEX IF NOT EXISTS idx_record_visit ON t_scale_record(visit_id);
CREATE INDEX IF NOT EXISTS idx_record_scale ON t_scale_record(scale_code);
CREATE INDEX IF NOT EXISTS idx_record_status ON t_scale_record(status);

-- 答案明细表
CREATE TABLE IF NOT EXISTS t_scale_answer (
    answer_id         INTEGER PRIMARY KEY AUTOINCREMENT,
    record_id         INTEGER NOT NULL,
    item_code         TEXT    NOT NULL,
    answer_code       TEXT,                       -- 单选编码；多选逗号分隔；NA=9
    answer_num        REAL,                        -- 数值/计时/条目得分
    answer_text       TEXT,                        -- 自由文本
    answer_score      REAL,                        -- 该条目得分
    option_extra_json TEXT,                        -- 附加结构：频率/严重度/试次/提示次数
    updated_at        TEXT    NOT NULL,
    FOREIGN KEY (record_id) REFERENCES t_scale_record(record_id),
    FOREIGN KEY (item_code) REFERENCES t_item_def(item_code),
    UNIQUE (record_id, item_code)
);

CREATE INDEX IF NOT EXISTS idx_answer_record ON t_scale_answer(record_id);
