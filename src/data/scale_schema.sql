-- =============================================================================
-- 统一结果库建表脚本（第五阶段，C 负责）· 发布包 AD 量表统一结果数据库 v1.0.0
--
-- 来源：发布包 sqlite.sql（三选一中的 SQLite 方言），结构、列名、约束、索引原样保留。
-- 重要约束（见 docs/requirements/AD量表统一结果数据库_统一要求.md 2.2）：
--   1. 本脚本使用普通 CREATE TABLE，不具备幂等性，正式库只应执行一次；
--   2. 不得并入每次启动都运行的 schema.sql 初始化脚本；
--   3. 表已存在时安装接口会跳过本脚本，避免重复建表报错；
--   4. 本机 SQLite 须支持 STRICT 表与 JSON 功能（发布包基于 3.54.1）。
-- =============================================================================

PRAGMA foreign_keys = ON;
BEGIN;
CREATE TABLE scale_response (
    hospital_id TEXT NOT NULL,
    response_id TEXT NOT NULL,
    patient_id TEXT NOT NULL,
    scale_code TEXT NOT NULL,
    assessment_date TEXT CHECK (assessment_date BETWEEN '1000-01-01' AND '9999-12-31' AND date(assessment_date, '+0 days') IS assessment_date) NOT NULL,
    revision INTEGER NOT NULL CHECK (revision > 0),
    PRIMARY KEY (hospital_id, response_id),
    CHECK (length(hospital_id) BETWEEN 1 AND 96 AND TRIM(hospital_id) = hospital_id),
    CHECK (length(response_id) BETWEEN 1 AND 128 AND TRIM(response_id) = response_id),
    CHECK (length(patient_id) BETWEEN 1 AND 128 AND TRIM(patient_id) = patient_id),
    CHECK (length(scale_code) BETWEEN 1 AND 64 AND TRIM(scale_code) = scale_code)
) STRICT;

CREATE TABLE scale_result (
    hospital_id TEXT NOT NULL,
    response_id TEXT NOT NULL,
    field_code TEXT NOT NULL,
    occurrence_key TEXT NOT NULL DEFAULT 'default',
    purpose TEXT NOT NULL,
    value_type TEXT NOT NULL,
    value TEXT CHECK (value IS NULL OR json_valid(value) = 1),
    answer_state TEXT NOT NULL,
    option_code TEXT,
    PRIMARY KEY (hospital_id, response_id, field_code, occurrence_key),
    FOREIGN KEY (hospital_id, response_id)
        REFERENCES scale_response (hospital_id, response_id) ON DELETE CASCADE,
    CHECK (length(field_code) BETWEEN 1 AND 160 AND TRIM(field_code) = field_code),
    CHECK (occurrence_key = 'default' OR (length(occurrence_key) BETWEEN 1 AND 9 AND occurrence_key GLOB '[1-9]*' AND occurrence_key NOT GLOB '*[^0-9]*')),
    CHECK (value_type <> 'texts' OR occurrence_key = 'default'),
    CHECK (purpose IN ('response', 'rating', 'derived', 'clinical', 'diagnosis', 'follow_up')),
    CHECK (value_type IN ('number', 'choice', 'choices', 'text', 'texts', 'date', 'time', 'duration')),
    CHECK (answer_state IN (
        'answered', 'blank', 'unknown', 'not_tested', 'not_checked', 'not_obtained',
        'not_applicable', 'na', 'skipped', 'refused', 'unable', 'no_informant', 'informant_refused'
    )),
    CHECK (option_code IS NULL OR (
        answer_state <> 'answered' AND value_type IN ('choice', 'choices') AND length(option_code) BETWEEN 1 AND 128 AND TRIM(option_code) = option_code
    )),
    CHECK ((answer_state = 'answered' AND value IS NOT NULL)
        OR (answer_state <> 'answered' AND value IS NULL)),
    CHECK (value IS NULL OR (
        (value_type = 'number' AND json_type(value) IN ('integer', 'real'))
        OR (value_type = 'duration' AND json_type(value) = 'integer' AND json_extract(value, '$') BETWEEN 0 AND 4294967295)
        OR (value_type IN ('choice', 'text', 'date', 'time') AND json_type(value) = 'text')
        OR (value_type IN ('choices', 'texts') AND json_type(value) = 'array')
    ))
) STRICT;

CREATE INDEX scale_response_patient_idx ON scale_response (hospital_id, patient_id, assessment_date);
CREATE INDEX scale_response_scale_idx ON scale_response (scale_code, assessment_date);
CREATE INDEX scale_result_field_idx ON scale_result (field_code, answer_state);
COMMIT;
