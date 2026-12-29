-- =============================================================================
-- 老年痴呆症量表输入系统 · 数据库初始化脚本（第三阶段：基础管理）
-- 数据库：SQLite（文件型，离线运行）
-- 范围：医院表、患者表、随访表、同步合并元数据表、编码字典表
-- 说明：量表定义/条目/作答/答案表在第四阶段启用，见 docs/database/phase3-implementation/01b_第四阶段预留_schema_scale.sql
--
-- 约定：
--   1. 本地自增主键仅用于本机关联；跨设备合并使用 *_uuid（全局唯一）
--   2. 时间统一文本格式：日期 YYYY-MM-DD，时间戳 YYYY-MM-DD HH:MM:SS
--   3. 取值一律存编码，中文标签由数据字典 / t_code_dict 翻译
--   4. 删除采用软删除（is_deleted=1），不物理删行
--
-- 幂等性要求（重要）：
--   本脚本由 DbConnection::open() 在每次启动时执行，必须可重复执行且结果一致。
--   因此建表使用 CREATE TABLE IF NOT EXISTS，字典初始化使用 INSERT OR IGNORE。
--   若字典文案需要调整，请改 UPDATE 语句或提升脚本版本，不要改成裸 INSERT。
-- =============================================================================

PRAGMA foreign_keys = ON;

-- -----------------------------------------------------------------------------
-- 1. 医院表 t_hospital
-- -----------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS t_hospital (
    hospital_id      INTEGER PRIMARY KEY AUTOINCREMENT,
    hospital_uuid    TEXT    NOT NULL UNIQUE,          -- 全局唯一标识（合并用）
    hospital_code    TEXT    NOT NULL UNIQUE,          -- 机构业务编码
    hospital_name    TEXT    NOT NULL,                 -- 医院名称
    address          TEXT,                             -- 地址（界面上的“所在地区/地址”）
    contact_person   TEXT,                             -- 联系人
    contact_phone    TEXT,                             -- 联系电话
    row_version      INTEGER NOT NULL DEFAULT 1,       -- 记录版本号（冲突检测用）
    sync_status      INTEGER NOT NULL DEFAULT 0,       -- 0 本地新建 1 已上传 2 已合并
    created_at       TEXT    NOT NULL,
    updated_at       TEXT    NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_hospital_code ON t_hospital(hospital_code);

-- -----------------------------------------------------------------------------
-- 2. 患者表 t_patient
-- -----------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS t_patient (
    patient_id        INTEGER PRIMARY KEY AUTOINCREMENT,
    patient_uuid      TEXT    NOT NULL UNIQUE,         -- 全局唯一标识
    hospital_id       INTEGER NOT NULL,                -- 建档医院
    patient_no        TEXT,                            -- 院内编号
    name              TEXT    NOT NULL,                -- 姓名
    id_card           TEXT,                            -- 证件号码（合并匹配键）
    gender            INTEGER,                         -- 1 男 2 女（见字典 4.1）
    birth_date        TEXT,                            -- 出生日期 YYYY-MM-DD
    education_years   INTEGER,                         -- 受教育年限
    occupation        TEXT,                            -- 职业
    occupation_type   INTEGER,                         -- 工作性质（字典 4.2）
    marital_status    INTEGER,                         -- 婚姻状况（字典 4.3）
    phone1            TEXT,                            -- 手机 1
    phone2            TEXT,                            -- 手机 2
    wechat            TEXT,                            -- 微信号
    address           TEXT,                            -- 住址
    case_source       INTEGER,                         -- 病例来源（字典 4.4）
    consent_signed    INTEGER NOT NULL DEFAULT 0,      -- 知情同意 0 否 1 是
    consent_date      TEXT,                            -- 同意签署日期
    researcher_name   TEXT,                            -- 基线研究者
    diagnosis         TEXT,                            -- 诊断（一期可空）
    remark            TEXT,                            -- 备注
    is_deleted        INTEGER NOT NULL DEFAULT 0,      -- 0 正常 1 软删除
    row_version       INTEGER NOT NULL DEFAULT 1,
    sync_status       INTEGER NOT NULL DEFAULT 0,
    created_at        TEXT    NOT NULL,
    updated_at        TEXT    NOT NULL,
    FOREIGN KEY (hospital_id) REFERENCES t_hospital(hospital_id)
);

CREATE INDEX IF NOT EXISTS idx_patient_hospital ON t_patient(hospital_id);
CREATE INDEX IF NOT EXISTS idx_patient_idcard   ON t_patient(id_card);
CREATE INDEX IF NOT EXISTS idx_patient_name     ON t_patient(name);

-- 院内编号只在所属医院内唯一（制度要求，见第二阶段数据字典 2.2）。
-- 软删除的记录不占用编号，因此把排除条件写进部分索引，而不是表级 UNIQUE。
CREATE UNIQUE INDEX IF NOT EXISTS uq_patient_local_code
    ON t_patient(hospital_id, patient_no)
    WHERE patient_no IS NOT NULL AND patient_no <> '' AND is_deleted = 0;

-- -----------------------------------------------------------------------------
-- 3. 随访（就诊）表 t_visit
-- -----------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS t_visit (
    visit_id            INTEGER PRIMARY KEY AUTOINCREMENT,
    visit_uuid          TEXT    NOT NULL UNIQUE,       -- 全局唯一标识
    patient_id          INTEGER NOT NULL,
    hospital_id         INTEGER NOT NULL,
    visit_seq           INTEGER NOT NULL DEFAULT 1,     -- 1 基线 2 第一次随访…
    visit_type          INTEGER NOT NULL DEFAULT 1,    -- 1 基线 2 随访（字典 4.5）
    visit_date          TEXT    NOT NULL,              -- 就诊日期 YYYY-MM-DD
    researcher_name     TEXT,                          -- 本次研究者
    informant_present   INTEGER,                       -- 知情者是否在场 0 否 1 是
    informant_relation  INTEGER,                       -- 知情者关系（字典 4.6）
    planned_next_visit  TEXT,                          -- 预计下次随访日期
    diagnosis           TEXT,                          -- 本次诊断
    status              INTEGER NOT NULL DEFAULT 1,    -- 1 进行中 2 已完成（字典 4.7）
    remark              TEXT,
    row_version         INTEGER NOT NULL DEFAULT 1,
    sync_status         INTEGER NOT NULL DEFAULT 0,
    created_at          TEXT    NOT NULL,
    updated_at          TEXT    NOT NULL,
    FOREIGN KEY (patient_id)  REFERENCES t_patient(patient_id),
    FOREIGN KEY (hospital_id) REFERENCES t_hospital(hospital_id)
);

CREATE INDEX IF NOT EXISTS idx_visit_patient  ON t_visit(patient_id);
CREATE INDEX IF NOT EXISTS idx_visit_hospital ON t_visit(hospital_id);
CREATE INDEX IF NOT EXISTS idx_visit_date     ON t_visit(visit_date);

-- -----------------------------------------------------------------------------
-- 4. 同步合并元数据表 t_sync_meta（预留，第六阶段合并功能使用）
-- -----------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS t_sync_meta (
    meta_id              INTEGER PRIMARY KEY AUTOINCREMENT,
    entity_type          TEXT    NOT NULL,            -- patient / visit / record / answer
    entity_uuid          TEXT    NOT NULL,
    source_hospital_code TEXT    NOT NULL,
    source_device        TEXT,
    last_sync_at         TEXT,
    merge_state          INTEGER NOT NULL DEFAULT 0,  -- 0 未同步 1 已上传 2 已合并 3 冲突待处理
    conflict_note        TEXT,
    created_at           TEXT    NOT NULL,
    updated_at           TEXT    NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_sync_entity ON t_sync_meta(entity_type, entity_uuid);

-- -----------------------------------------------------------------------------
-- 5. 通用编码字典表 t_code_dict（界面选项中文标签翻译用）
-- -----------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS t_code_dict (
    dict_id     INTEGER PRIMARY KEY AUTOINCREMENT,
    dict_group  TEXT    NOT NULL,      -- 分组：gender / marital_status / informant_relation …
    code_value  TEXT    NOT NULL,      -- 库内存储编码
    code_label  TEXT    NOT NULL,      -- 界面中文标签
    sort_order  INTEGER NOT NULL DEFAULT 0,
    UNIQUE (dict_group, code_value)
);

-- -----------------------------------------------------------------------------
-- 6. 量表会话本地扩展表 t_scale_session（第四五阶段）
--    保存版本、录入者、评定者、整套计时与状态；不进统一结果表，
--    通过 (hospital_id, response_id) 关联 scale_response。
-- -----------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS t_scale_session (
    hospital_id    TEXT    NOT NULL,
    response_id    TEXT    NOT NULL,
    patient_id     TEXT    NOT NULL,
    scale_code     TEXT    NOT NULL,
    assessment_date TEXT,                             -- 评估日期 YYYY-MM-DD，与主表一致
    scale_version  TEXT,
    submitter_id   TEXT,
    evaluator_id   TEXT,
    state          TEXT    NOT NULL DEFAULT 'draft',  -- draft / submitted / voided
    elapsed_ms     INTEGER NOT NULL DEFAULT 0,
    created_at_ms  INTEGER NOT NULL,
    updated_at_ms  INTEGER NOT NULL,
    notes          TEXT,
    revision       INTEGER NOT NULL DEFAULT 1,
    PRIMARY KEY (hospital_id, response_id)
);

CREATE INDEX IF NOT EXISTS idx_session_scale ON t_scale_session(scale_code, state);

-- -----------------------------------------------------------------------------
-- 7. 草稿明细表 t_scale_draft_result（未生效答案只存本地扩展层）
--    草稿不写入统一结果表；正式生效后，草稿明细由写入层清理。
-- -----------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS t_scale_draft_result (
    hospital_id    TEXT    NOT NULL,
    response_id    TEXT    NOT NULL,
    field_code     TEXT    NOT NULL,
    occurrence_key TEXT    NOT NULL DEFAULT 'default',
    purpose        TEXT    NOT NULL,
    value_type     TEXT    NOT NULL,
    value_json     TEXT,
    answer_state   TEXT    NOT NULL,
    option_code    TEXT,
    PRIMARY KEY (hospital_id, response_id, field_code, occurrence_key),
    FOREIGN KEY (hospital_id, response_id)
        REFERENCES t_scale_session(hospital_id, response_id) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_draft_response ON t_scale_draft_result(hospital_id, response_id);

-- -----------------------------------------------------------------------------
-- 8. 患者界面扩展表 t_patient_profile（第六阶段 C-02 整改新增）
--    t_patient 已有姓名、证件、电话、学历、住址等列，但联系人、与患者关系、
--    在访/已归档状态没有对应列。为不改动第三阶段已交付的基础表结构（避免
--    ALTER TABLE 迁移），把这些界面必需字段放在本扩展表，按 patient_uuid 关联。
--    统一库 patient_id 一律取 t_patient.patient_uuid（脱敏 UUID），不写自增整数。
-- -----------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS t_patient_profile (
    patient_uuid     TEXT    PRIMARY KEY,
    contact_name     TEXT,                             -- 联系人姓名
    contact_relation TEXT,                             -- 与患者关系
    contact_phone    TEXT,                             -- 联系人电话
    status           TEXT    NOT NULL DEFAULT '在访',   -- 在访 / 已归档
    plan_scale_total INTEGER NOT NULL DEFAULT 0,       -- 计划量表项数（第六阶段用）
    updated_at       TEXT    NOT NULL,
    FOREIGN KEY (patient_uuid) REFERENCES t_patient(patient_uuid) ON DELETE CASCADE
);


-- =============================================================================
-- 初始化通用字典数据（与数据字典文档第四节保持一致）
-- 使用 INSERT OR IGNORE：脚本每次启动都会执行，重复插入被唯一约束静默忽略。
-- =============================================================================
INSERT OR IGNORE INTO t_code_dict (dict_group, code_value, code_label, sort_order) VALUES
    ('gender',             '1', '男',              1),
    ('gender',             '2', '女',              2),
    ('occupation_type',    '1', '脑力劳动者',      1),
    ('occupation_type',    '2', '体力劳动者',      2),
    ('occupation_type',    '3', '脑力+体力',       3),
    ('occupation_type',    '4', '其他',            4),
    ('marital_status',     '1', '已婚（配偶健在）', 1),
    ('marital_status',     '2', '未婚',            2),
    ('marital_status',     '3', '离异',            3),
    ('marital_status',     '4', '丧偶',            4),
    ('marital_status',     '5', '再婚',            5),
    ('case_source',        '1', '社区',            1),
    ('case_source',        '2', '医院',            2),
    ('visit_type',         '1', '基线',            1),
    ('visit_type',         '2', '随访',            2),
    ('informant_relation', '1', '配偶/老伴',       1),
    ('informant_relation', '2', '子女',            2),
    ('informant_relation', '3', '孙子女',          3),
    ('informant_relation', '4', '父母',            4),
    ('informant_relation', '5', '兄弟姐妹',        5),
    ('informant_relation', '6', '朋友',            6),
    ('informant_relation', '9', '其他',            9),
    ('visit_status',       '1', '进行中',          1),
    ('visit_status',       '2', '已完成',          2);