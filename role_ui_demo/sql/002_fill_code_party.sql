-- =============================================================================
-- 迁移 002：患者填写码与答案提供者（演示用整改补丁）
-- 说明：
--   1. 患者/家属不建账号：医生在随访里生成一次性填写码，码本身绑定
--      患者 + 随访 + 量表，离线也能在本机校验。
--   2. 统一结果表 scale_response 按发布包要求不得改结构，“谁填的”记在
--      本地侧表 t_response_party，导出/合并时按 (hospital_id, response_id) 关联补齐。
-- =============================================================================

CREATE TABLE IF NOT EXISTS t_fill_code (
    code            TEXT    PRIMARY KEY,               -- 6 位数字填写码
    hospital_code   TEXT    NOT NULL,
    patient_uuid    TEXT    NOT NULL,
    visit_uuid      TEXT    NOT NULL,
    scale_code      TEXT    NOT NULL,
    respondent_hint TEXT    NOT NULL DEFAULT 'self',   -- self 患者自评 / family 家属知情者
    status          TEXT    NOT NULL DEFAULT 'active', -- active / used / revoked
    expires_at      TEXT,
    used_count      INTEGER NOT NULL DEFAULT 0,
    created_by      TEXT,
    created_at      TEXT    NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_fill_code_patient ON t_fill_code(patient_uuid, status);

CREATE TABLE IF NOT EXISTS t_response_party (
    hospital_id        TEXT NOT NULL,                  -- 与 scale_response.hospital_id 一致
    response_id        TEXT NOT NULL,                  -- 与 scale_response.response_id 一致
    respondent_type    TEXT NOT NULL,                  -- patient / informant / clinician
    respondent_relation TEXT,                           -- 家属与患者关系（字典 4.6）
    operator_type      TEXT NOT NULL,                  -- 实际录入者：doctor / patient / family
    operator_id        TEXT,                           -- 账号或填写码
    fill_code          TEXT,
    recorded_at        TEXT NOT NULL,
    PRIMARY KEY (hospital_id, response_id)
);
