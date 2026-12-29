-- =============================================================================
-- 迁移 001：账号与审计
-- 说明：
--   1. 主工程 schema.sql 每次启动都执行且幂等，只负责"基础表 + 字典"；
--      本文件属于按版本号顺序执行、只执行一次的迁移脚本，由 src/auth 下的
--      迁移器统一管理（t_schema_version 记录版本、checksum 与应用时间）。
--   2. 不修改 C 的 schema.sql / scale_schema.sql：本文件只新增表，不动既有结构。
--   3. 账号密码只存 PBKDF2-HMAC-SHA256 派生值与随机盐，不存明文。
--   4. 审计日志用 prev_hash → row_hash 串成哈希链，便于发现人为篡改。
-- =============================================================================

CREATE TABLE IF NOT EXISTS t_user (
    user_id             INTEGER PRIMARY KEY AUTOINCREMENT,
    hospital_code       TEXT    NOT NULL,              -- 账号所属医院编码（多医院隔离）
    account             TEXT    NOT NULL,              -- 工号/登录名
    display_name        TEXT    NOT NULL,              -- 界面显示名
    role                TEXT    NOT NULL DEFAULT 'doctor',  -- doctor / admin
    password_algo       TEXT    NOT NULL DEFAULT 'pbkdf2-sha256',
    password_iterations INTEGER NOT NULL DEFAULT 120000,
    password_salt       TEXT    NOT NULL,
    password_hash       TEXT    NOT NULL,
    active              INTEGER NOT NULL DEFAULT 1,
    created_at          TEXT    NOT NULL,
    UNIQUE (hospital_code, account)
);

CREATE TABLE IF NOT EXISTS t_audit_log (
    log_id        INTEGER PRIMARY KEY AUTOINCREMENT,
    logged_at     TEXT    NOT NULL,
    actor_type    TEXT    NOT NULL,                    -- doctor / patient / family / system
    actor_id      TEXT    NOT NULL,                    -- 账号、身份证号或 system
    hospital_code TEXT,
    action        TEXT    NOT NULL,                    -- login / save_draft / submit / merge / backup
    target_type   TEXT,                                -- response / patient / visit / database
    target_id     TEXT,
    detail        TEXT,
    prev_hash     TEXT    NOT NULL,
    row_hash      TEXT    NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_audit_at     ON t_audit_log(logged_at);
CREATE INDEX IF NOT EXISTS idx_audit_target ON t_audit_log(target_type, target_id);
