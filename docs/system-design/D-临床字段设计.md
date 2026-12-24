# D-临床字段设计

> 阶段：第二阶段（总体设计、原型和数据字典）  
> D 负责临床字段设计。根据 [A-02 书面裁定](../project-overview/分工.md)，GDS 页面、计分与字段映射也由 D 负责。
> 第二阶段历史设计（已由第五阶段统一结果库取代）遵循 C 的量表 EAV 设计，`item_type` 使用 C 字典枚举（单选 `single_choice`、多选 `multi_choice`、数字 `number`、文本 `text`、日期 `date`、分级评分 `score_level`、是/否 `yes_no`）；条目编码写入 `t_item_def.item_code`，选项存储到 `options_json`，答案写入 `t_scale_answer`。单选/多选存 `answer_code`（多选按 C 约定用逗号分隔），数值/评分存 `answer_num`/`answer_score`，自由文本存 `answer_text`。日期统一 `YYYY-MM-DD`。这里的条目编码是稳定业务编码，不依赖界面顺序。

> **第五阶段补充**　下列编码用于项目内部。统一结果库的字段与类型按 [统一接入指南](../requirements/AD量表统一结果数据库_统一要求.md) 和发布包 v1.0.0 执行。11 个页签的实际保存范围、D 侧 260 行公共字段及新增题目对照见 [临床字段映射表](D-临床字段映射表.md)。草稿允许缺少条件必填项，提交时校验当前可见项。

## 1. 临床字段数据字典

“必填条件”是录入校验建议：基线记录保存时字段可空；提交量表时，仅当触发条件成立才必填。每个答案/评分均有独立编码。选项的精确标签和存储值见第3节。

| 字段编码 | 中文含义 | 数据类型 | 允许值/单位 | 必填条件 | 原表出处 |
|---|---|---|---|---|---|
| CONSENT_SIGNED | 知情同意状态 | INTEGER | 0未签署，1已签署 | 本页记录是否签署，勾选后提交须填签名和日期。整份基线生效由集成流程校验 | 基线表p.2；映射C `consent_signed` |
| CONSENT_SUBJECT_SIGN | 受访者签名 | TEXT | 签名文本 | CONSENT_SIGNED=1 | 基线表p.2 |
| CONSENT_SUBJECT_DATE | 受访者签署日期 | TEXT | YYYY-MM-DD | CONSENT_SIGNED=1 | 基线表p.2 |
| CONSENT_INVESTIGATOR_SIGN | 主试签名 | TEXT | 签名文本 | CONSENT_SIGNED=1 | 基线表p.2 |
| CONSENT_INVESTIGATOR_DATE | 主试签署日期 | TEXT | YYYY-MM-DD | CONSENT_SIGNED=1 | 基线表p.2 |
| GENERAL_NAME | 患者姓名 | TEXT | 文本 | 建档必填；患者主表 `name` | 封面p.1 |
| GENERAL_ID_CARD | 身份证号码 | TEXT | 原表18位格 | 可选；患者主表 `id_card` | 封面p.1 |
| GENERAL_ADDRESS | 地址 | TEXT | 文本 | 可选；患者主表 `address` | 封面p.1 |
| GENERAL_RESEARCHER | 研究者姓名 | TEXT | 文本 | 可选；基线随访研究者 | 封面p.1 |
| GENERAL_START_DATE | 开始日期 | TEXT | YYYY-MM-DD | 建议必填 | 封面p.1 |
| GENERAL_DIAGNOSIS | 诊断 | TEXT | 文本 | 可选 | 封面p.1 |
| GENERAL_REMARK | 备注 | TEXT | 文本 | 可选 | 封面p.1 |
| GENERAL_A1_GENDER | 性别 | INTEGER | 1男，2女 | 提交一般资料必填 | A1/p.3；C `t_patient.gender` |
| GENERAL_A2_AGE | 年龄 | INTEGER | 岁，非负整数 | 可选；建议从出生日期计算，不重复保存 | A2/p.3 |
| GENERAL_A3_BIRTH_DATE | 出生日期 | TEXT | YYYY-MM-DD | 可选；患者主表 `birth_date` | A3/p.3 |
| GENERAL_A4_HEIGHT | 身高 | REAL | cm | 可选，>0 | A4/p.3 |
| GENERAL_A5_WEIGHT | 体重 | REAL | kg | 可选，>0 | A5/p.3 |
| GENERAL_A6_EDUCATION_YEARS | 受教育年限 | INTEGER | 年；建议0–30 | 可选；患者主表 `education_years` | A6/p.3 |
| GENERAL_A7_OCCUPATION | 职业 | TEXT | 1干部，2工人，3农民，4个体商业人员，5其他（开放填空，注明具体职业） | 可选；患者主表 `occupation` | A7/p.3；定稿 D1 |
| GENERAL_A7_OTHER | 其他职业 | TEXT | 具体职业 | GENERAL_A7_OCCUPATION=5 时提交必填 | A7/p.3，a7_other |
| GENERAL_A7_1_OCCUPATION_TYPE | 工作性质 | INTEGER | 1脑力，2体力，3脑力+体力，4其他 | 可选；患者主表 `occupation_type` | A7.1/p.3 |
| GENERAL_A8_MARITAL | 婚姻状况 | INTEGER | 1已婚配偶健在，2未婚，3离异，4丧偶，5再婚 | 可选；患者主表 `marital_status` | A8/p.3 |
| GENERAL_A9_1_LIVING | 近一年居住安排 | INTEGER | 1独居，2与家人同住 | 提交一般资料必填建议 | A9.1/p.3 |
| GENERAL_A9_2_CORESIDENTS | 同住人员 | TEXT | 多选：1配偶，2子女，3孙子女，4父母，5其他，9 NA | A9.1=2时可填；提交时按适用性 | A9.2/p.3 |
| GENERAL_A9_2_OTHER | 其他同住人员说明 | TEXT | 文本 | 同住人员含5时建议必填 | A9.2/p.3；原表未印说明格 |
| GENERAL_A9_3_SIBLINGS | 是否有健在兄弟姐妹 | INTEGER | 1无，2有 | 可选 | A9.3/p.3 |
| GENERAL_A9_4_FRIENDS | 可获支持的密切朋友数 | INTEGER | 1无，2为1–2人，3为3–5人，4为≥6人 | 可选 | A9.4/p.3 |
| GENERAL_A9_5_NEIGHBORS | 与邻居关系 | INTEGER | 1点头之交，2遇困难稍关心，3有些邻居关心，4大多数关心 | 可选 | A9.5/p.3 |
| GENERAL_PHONE1 | 手机号码1 | TEXT | 11 位大陆手机号（1 开头，如 13812345678）；只收手机号，不收录座机 | 可选；患者主表 `phone1` | p.3 |
| GENERAL_PHONE2 | 手机号码2 | TEXT | 同手机号码1：11 位大陆手机号（1 开头）；只收手机号 | 可选；患者主表 `phone2` | p.3 |
| GENERAL_WECHAT | 微信号 | TEXT | 文本 | 可选；患者主表 `wechat` | p.3 |
| GENERAL_A10_CASE_SOURCE | 病例来源 | INTEGER | 1社区，2医院 | 可选；患者主表 `case_source` | A10/p.3 |
| PAST_B1_CVD | 脑血管病史 | INTEGER | 1是，2否 | 提交既往史必填建议 | B1/p.4 |
| PAST_B1_1_CVD_YEARS | 脑血管病患病年限 | REAL | 年 | PAST_B1_CVD=1 | B1.1/p.4 |
| PAST_B1_2_CVD_TYPE | 脑血管病类型 | INTEGER | 1多发脑梗死，2关键部位梗死，3腔隙性脑梗死/白质变性，4脑出血，5其他 | PAST_B1_CVD=1 | B1.2/p.4 |
| PAST_B1_3_CVD_MED | 脑血管病规律服药 | INTEGER | 1是，2否 | PAST_B1_CVD=1 | B1.3/p.4 |
| PAST_B1_4_CVD_STABLE | 脑血管病情稳定 | INTEGER | 1是，2否 | PAST_B1_CVD=1 | B1.4/p.4 |
| PAST_B1_5_CVD_ACUTE_COG | 脑血管病致急性认知障碍 | INTEGER | 1是，2否 | PAST_B1_CVD=1 | B1.5/p.4 |
| PAST_B2_HTN | 高血压史 | INTEGER | 1是，2否 | 提交既往史必填建议 | B2/p.4 |
| PAST_B2_1_HTN_YEARS | 高血压年限 | REAL | 年 | PAST_B2_HTN=1 | B2.1/p.4 |
| PAST_B2_2_MAX_BP | 最高血压 | TEXT | 收缩压/舒张压，mmHg | PAST_B2_HTN=1 | B2.2/p.4 |
| PAST_B2_3_HTN_MED | 高血压规律服药 | INTEGER | 1是，2否 | PAST_B2_HTN=1 | B2.3/p.4 |
| PAST_B2_4_USUAL_BP | 平素血压 | TEXT | 收缩压/舒张压，mmHg | PAST_B2_HTN=1 | B2.4/p.4 |
| PAST_B2_5_HTN_STABLE | 血压稳定 | INTEGER | 1是，2否 | PAST_B2_HTN=1 | B2.5/p.4 |
| PAST_B3_DIABETES | 糖尿病史 | INTEGER | 1是，2否 | 提交既往史必填建议 | B3/p.4 |
| PAST_B3_1_DIAB_YEARS | 糖尿病年限 | REAL | 年 | PAST_B3_DIABETES=1 | B3.1/p.4 |
| PAST_B3_2_DIAB_MED | 糖尿病规律服药 | INTEGER | 1是，2否 | PAST_B3_DIABETES=1 | B3.2/p.4 |
| PAST_B3_3_DIAB_STABLE | 血糖稳定 | INTEGER | 1是，2否 | PAST_B3_DIABETES=1 | B3.3/p.4 |
| PAST_B4_CAD | 冠心病史 | INTEGER | 1是，2否 | 提交既往史必填建议 | B4/p.4 |
| PAST_B4_1_CAD_YEARS | 冠心病年限 | REAL | 年 | PAST_B4_CAD=1 | B4.1/p.4 |
| PAST_B4_2_CAD_MED | 冠心病规律服药 | INTEGER | 1是，2否 | PAST_B4_CAD=1 | B4.2/p.4 |
| PAST_B4_3_CAD_STABLE | 冠心病稳定 | INTEGER | 1是，2否 | PAST_B4_CAD=1 | B4.3/p.4 |
| PAST_B4_4_HEART_FAILURE | 心功能不全 | INTEGER | 1是，2否 | PAST_B4_CAD=1 | B4.4/p.4 |
| PAST_B5_HYPERLIPID | 高脂血症史 | INTEGER | 1是，2否 | 提交既往史必填建议 | B5/p.5 |
| PAST_B5_1_HYPERLIPID_YEARS | 高脂血症年限 | REAL | 年 | PAST_B5_HYPERLIPID=1 | B5.1/p.5 |
| PAST_B5_2_HYPERLIPID_MED | 高脂血症规律服药 | INTEGER | 1是，2否 | PAST_B5_HYPERLIPID=1 | B5.2/p.5 |
| PAST_B5_3_HYPERLIPID_STABLE | 高脂血症稳定 | INTEGER | 1是，2否 | PAST_B5_HYPERLIPID=1 | B5.3/p.5 |
| PAST_B6_ANEMIA | 贫血史 | INTEGER | 1是，2否 | 提交既往史必填建议 | B6/p.5 |
| PAST_B6_1_ANEMIA_YEARS | 贫血年限 | REAL | 年 | PAST_B6_ANEMIA=1；原题号CB.1 | CB.1/p.5；定稿 D2 |
| PAST_B6_2_ANEMIA_MED | 贫血规律服药 | INTEGER | 1是，2否 | PAST_B6_ANEMIA=1；原题号CB.2 | CB.2/p.5；定稿 D2 |
| PAST_B6_3_ANEMIA_STABLE | 贫血稳定 | INTEGER | 1是，2否 | PAST_B6_ANEMIA=1；原题号CB.3 | CB.3/p.5；定稿 D2 |
| PAST_B7_CO | CO中毒史 | INTEGER | 1是，2否 | 提交既往史必填建议 | B7/p.5 |
| PAST_B7_1_CO_YEARS | CO中毒年限 | REAL | 年 | PAST_B7_CO=1 | B7.1/p.5 |
| PAST_B7_2_CO_ACUTE_COG | CO中毒致急性认知障碍 | INTEGER | 1是，2否 | PAST_B7_CO=1 | B7.2/p.5 |
| PAST_B7_3_CO_WORSEN_COG | CO中毒加重原认知障碍 | INTEGER | 1是，2否 | PAST_B7_CO=1 | B7.3/p.5 |
| PAST_B8_ANESTHESIA | 手术全麻史 | INTEGER | 1是，2否 | 提交既往史必填建议 | B8/p.5 |
| PAST_B8_1_ANESTHESIA_YEARS | 手术全麻年限 | REAL | 年 | PAST_B8_ANESTHESIA=1 | B8.1/p.5 |
| PAST_B8_2_ANESTHESIA_ACUTE_COG | 全麻致急性认知障碍 | INTEGER | 1是，2否 | PAST_B8_ANESTHESIA=1 | B8.2/p.5 |
| PAST_B8_3_ANESTHESIA_WORSEN_COG | 全麻加重原认知障碍 | INTEGER | 1是，2否 | PAST_B8_ANESTHESIA=1 | B8.3/p.5 |
| PAST_B9_THYROID | 甲状腺功能异常史 | INTEGER | 1是，2否 | 提交既往史必填建议 | B9/p.5 |
| PAST_B9_1_THYROID_YEARS | 甲状腺异常年限 | REAL | 年 | PAST_B9_THYROID=1 | B9.1/p.5 |
| PAST_B9_2_THYROID_MED | 甲状腺异常规律服药 | INTEGER | 1是，2否 | PAST_B9_THYROID=1 | B9.2/p.5 |
| PAST_B9_3_THYROID_ACUTE_COG | 甲状腺异常致急性认知障碍 | INTEGER | 1是，2否 | PAST_B9_THYROID=1 | B9.3/p.5 |
| PAST_B9_4_THYROID_WORSEN_COG | 甲状腺异常加重认知障碍 | INTEGER | 1是，2否 | PAST_B9_THYROID=1 | B9.4/p.5 |
| PAST_B10_HEAD_INJURY | 脑外伤史 | INTEGER | 1是，2否 | 提交既往史必填建议 | B10/p.5 |
| PAST_B10_1_HEAD_INJURY_YEARS | 脑外伤年限 | REAL | 年 | PAST_B10_HEAD_INJURY=1 | B10.1/p.5 |
| PAST_B10_2_HEAD_INJURY_ACUTE_COG | 脑外伤致急性认知障碍 | INTEGER | 1是，2否 | PAST_B10_HEAD_INJURY=1 | B10.2/p.6 |
| PAST_B10_3_HEAD_INJURY_WORSEN_COG | 脑外伤加重认知障碍 | INTEGER | 1是，2否 | PAST_B10_HEAD_INJURY=1 | B10.3/p.6 |
| PAST_B11_DEMENTIA_FH | 痴呆家族史 | INTEGER | 1是，2否 | 提交既往史必填建议 | B11/p.6 |
| PAST_B11_1_FIRST_DEGREE_COUNT | 患病一级亲属数 | INTEGER | 人 | PAST_B11_DEMENTIA_FH=1 | B11.1/p.6 |
| PAST_B11_2_SECOND_DEGREE_COUNT | 患病二级亲属数 | INTEGER | 人 | PAST_B11_DEMENTIA_FH=1 | B11.2/p.6 |
| PAST_B12_MRI_CONTRA | 是否有MRI禁忌 | INTEGER | 1无，2有 | 可选 | B12/p.6 |
| PAST_B12_DETAILS | 不能做 MRI 的情况说明 | TEXT | 文本 | PAST_B12_MRI_CONTRA=2 时选填 | B12/p.6，b12_details |
| PAST_B13_OTHER | 其他既往史 | TEXT | 文本 | 可选 | B13/p.6 |
| PERSONAL_C1_SMOKING | 吸烟史 | INTEGER | 1是，2否 | 提交个人史必填建议 | C1/p.6 |
| PERSONAL_C1_1_SMOKING_YEARS | 吸烟年限 | REAL | 年 | PERSONAL_C1_SMOKING=1 | C1.1/p.6 |
| PERSONAL_C1_2_CIGARETTES_DAY | 每日吸烟量 | REAL | 支/日 | PERSONAL_C1_SMOKING=1 | C1.2/p.6 |
| PERSONAL_C1_3_QUIT_SMOKING | 是否已戒烟 | INTEGER | 1是，2否 | PERSONAL_C1_SMOKING=1 | C1.3/p.6 |
| PERSONAL_C1_4_QUIT_SMOKING_YEARS | 戒烟年限 | REAL | 年 | PERSONAL_C1_3_QUIT_SMOKING=1 | C1.4/p.6 |
| PERSONAL_C2_ALCOHOL_HISTORY | 饮酒史 | INTEGER | 1是，2否 | 提交个人史必填建议 | C2/p.6 |
| PERSONAL_C2_1_RED_WINE | 红酒日饮酒量 | REAL | 两/日 | PERSONAL_C2_ALCOHOL_HISTORY=1 | C2.1/p.6 |
| PERSONAL_C2_1_BAIJIU | 白酒日饮酒量 | REAL | 两/日 | PERSONAL_C2_ALCOHOL_HISTORY=1 | C2.1/p.6 |
| PERSONAL_C2_1_BEER | 啤酒日饮酒量 | REAL | 瓶/日 | PERSONAL_C2_ALCOHOL_HISTORY=1 | C2.1/p.6 |
| PERSONAL_C2_2_ALCOHOL_YEARS | 饮酒年限 | REAL | 年 | PERSONAL_C2_ALCOHOL_HISTORY=1 | C2.2/p.6 |
| PERSONAL_C2_3_QUIT_ALCOHOL | 是否已戒酒 | INTEGER | 1是，2否 | PERSONAL_C2_ALCOHOL_HISTORY=1 | C2.3/p.6 |
| PERSONAL_C2_3_1_QUIT_ALCOHOL_YEARS | 戒酒年限 | REAL | 年 | PERSONAL_C2_3_QUIT_ALCOHOL=1 | C2.3.1/p.6 |
| PERSONAL_C3_1_DIET | 饮食偏好 | INTEGER | 1素食，2肉食，3普通饮食 | 可选 | C3.1/p.6 |
| PERSONAL_C3_2_DRINKS | 平时是否饮酒 | INTEGER | 1是，2否 | 可选 | C3.2/p.6 |
| PERSONAL_C3_2_1_DRINK_FREQ | 平时饮酒频率 | INTEGER | 1每天，2每周多次，3每周一次，4很少，5从不 | PERSONAL_C3_2_DRINKS=1；选“从不”给一致性提示不阻断 | C3.2.1/p.6；定稿 D3 |
| PERSONAL_C3_3_TEA | 平时是否喝茶 | INTEGER | 1是，2否 | 可选 | C3.3/p.6 |
| PERSONAL_C3_3_1_TEA_FREQ | 喝茶频率 | INTEGER | 1每天，2每周多次，3每周一次，4很少，5从不 | PERSONAL_C3_3_TEA=1 | C3.3.1/p.6 |
| PERSONAL_C3_4_COFFEE | 平时是否喝咖啡 | INTEGER | 1是，2否 | 可选 | C3.4/p.7 |
| PERSONAL_C3_4_1_COFFEE_FREQ | 喝咖啡频率 | INTEGER | 1每天，2每周多次，3每周一次，4很少，5从不 | PERSONAL_C3_4_COFFEE=1 | C3.4.1/p.7 |
| PERSONAL_C3_5_FISH | 平时是否吃鱼 | INTEGER | 1是，2否 | 可选 | C3.5/p.7 |
| PERSONAL_C3_5_1_FISH_FREQ | 吃鱼频率 | INTEGER | 1每天，2每周多次，3每周一次，4很少，5从不 | PERSONAL_C3_5_FISH=1 | C3.5.1/p.7 |
| SCD_Q9_1 | 认为自己有记忆问题 | INTEGER | 1是，2否 | 提交SCD-Q9时必填建议 | D1/p.7 |
| SCD_Q9_2 | 回忆3–5天前对话困难 | INTEGER | 1是，2否 | 同上 | D2/p.7 |
| SCD_Q9_3 | 认为近两年有记忆问题 | INTEGER | 1是，2否 | 同上 | D3/p.7 |
| SCD_Q9_4 | 忘记重要日期频率 | INTEGER | 1经常，2偶尔，3从未 | 同上 | D4/p.7 |
| SCD_Q9_5 | 忘记常用号码频率 | INTEGER | 1经常，2偶尔，3从未 | 同上 | D5/p.7 |
| SCD_Q9_6 | 容易忘记要做/要说的事 | INTEGER | 1是，2否 | 同上 | D6/p.7 |
| SCD_Q9_7 | 到商店忘记要买什么频率 | INTEGER | 1经常，2偶尔，3从未 | 同上 | D7/p.7 |
| SCD_Q9_8 | 认为记忆力比5年前差 | INTEGER | 1是，2否 | 同上 | D8/p.7 |
| SCD_Q9_9 | 越来越记不住物品放置处 | INTEGER | 1是，2否 | 同上 | D9/p.7 |
| SCD_Q9_TOTAL | SCD-Q9总分 | REAL | 0–9 | 9题完成后计算 | p.7评分说明；定稿 D4 |
| HISTORY_CHIEF_COMPLAINT | 主诉 | TEXT | 文本 | 提交现病史时建议必填 | p.13 |
| HISTORY_CURRENT | 现病史概述 | TEXT | 文本 | 可选 | p.13 |
| HISTORY_COG_EXAMPLE | 认知障碍表现举例 | TEXT | 文本 | 可选 | p.13 |
| HISTORY_BPSD | 痴呆精神行为症状 | TEXT | 文本 | 可选 | p.13 |
| LAB_G1_SYPHILIS | 梅毒抗体阳性 | INTEGER | 1是/阳性，2否，3未查 | 可选；近1年 | G1/p.13 |
| LAB_G2_HCY | 同型半胱氨酸异常 | INTEGER | 1是，2否，3未查 | 可选；近1年 | G2/p.13 |
| LAB_G3_FOLATE | 叶酸缺乏 | INTEGER | 1是，2否，3未查 | 可选；近1年 | G3/p.13 |
| LAB_G4_B12 | 血清维生素B12降低 | INTEGER | 1是，2否，3未查 | 可选；近1年 | G4/p.13 |
| LAB_G5_THYROID | 甲状腺激素异常 | INTEGER | 1是，2否，3未查 | 可选；近1年 | G5/p.13 |
| LAB_G6_HEMOGLOBIN | 血红蛋白低下 | INTEGER | 1是，2否，3未查 | 可选；近1年 | G6/p.13 |
| BIO_I1_MRI_DONE | 是否做临床序列MRI | INTEGER | 1是，2否 | 可选 | I1/p.33 |
| BIO_I1_1_HIPPOCAMPAL_ATROPHY | 是否海马萎缩 | INTEGER | 1是，2否 | BIO_I1_MRI_DONE=1 | I1.1/p.33 |
| BIO_I1_1_2_HIPPOCAMPAL_GRADE | 海马萎缩程度 | INTEGER | 1轻度，2中度，3重度 | 海马萎缩=1 | I1.1.2/p.33 |
| BIO_I1_1_3_HIPPOCAMPAL_SIDE | 海马萎缩较重侧 | INTEGER | 1左，2右，3大致相同 | 海马萎缩=1 | I1.1.3/p.33 |
| BIO_I1_2_2_FRONTOTEMPORAL | 是否额颞叶萎缩 | INTEGER | 1是，2否 | MRI=1 | I1.2.2/p.33 |
| BIO_I1_2_2_1_ASYMMETRIC | 额颞叶是否非对称萎缩 | INTEGER | 1是，2否 | 额颞叶萎缩=1 | I1.2.2.1/p.33 |
| BIO_I1_2_2_2_STEPPED | 是否阶梯性萎缩 | INTEGER | 1是，2否 | 额颞叶萎缩=1 | I1.2.2.2/p.33 |
| BIO_I1_2_3_OTHER_ATROPHY | 是否其他部位萎缩 | INTEGER | 1是，2否 | MRI=1 | I1.2.3/p.33 |
| BIO_I1_2_3_OTHER_SITE | 其他萎缩部位 | TEXT | 文本 | 其他萎缩=1 | I1.2.3/p.33 |
| BIO_I2_ABETA_PET_DONE | 是否做Aβ-PET | INTEGER | 1是，2否 | 可选 | I2/p.33 |
| BIO_I2_ABETA_PET_ABNORMAL | Aβ-PET是否异常 | INTEGER | 1是，2否 | Aβ-PET=1 | I2/p.33 |
| BIO_I3_TAU_PET_DONE | 是否做tau-PET | INTEGER | 1是，2否 | 可选 | I3/p.33 |
| BIO_I3_TAU_PET_ABNORMAL | tau-PET是否异常 | INTEGER | 1是，2否 | tau-PET=1 | I3/p.33 |
| BIO_I4_CSF_DONE | 是否做脑脊液Aβ与Tau检查 | INTEGER | 1是，2否 | 可选 | I4/p.33 |
| BIO_I5_URINE_DONE | 是否做AD相关尿检查 | INTEGER | 1是，2否 | 可选 | I5/p.33 |
| BIO_I6_APOE_DONE | 是否做APOE ε4检查 | INTEGER | 1是，2否 | 可选 | I6/p.33 |
| BIO_I6_APOE_RESULT | APOE ε4检查结果 | TEXT | 原表称具体数值，值域待核 | 检查=1且结果已知 | I6/p.33 |
| BIO_PLASMA_AD_DONE | 是否做血浆AD标记物检查 | INTEGER | 1是，2否 | 可选；原题号“17”保留为 item_no 并标疑似误植 | p.33；定稿 D8 |
| BIO_PLASMA_AD_RESULT | 血浆AD标记物结果 | TEXT | 文本直存，单位按报告原文录入（如“6.5 pg/mL”） | 检查=1且结果已知 | p.33；定稿 D8 |
| HAMD_1 | 忧郁情绪评分 | INTEGER | 0–4 | 完成HAMD时必填 | F9.1/p.10 |
| HAMD_2 | 有罪感评分 | INTEGER | 0–4 | 同上 | F9.2/p.10 |
| HAMD_3 | 自杀评分 | INTEGER | 0–4 | 同上 | F9.3/p.10 |
| HAMD_4 | 入睡困难评分 | INTEGER | 0–2 | 同上 | F9.4/p.10 |
| HAMD_5 | 睡眠不深评分 | INTEGER | 0–2（见定稿 D5） | 同上 | F9.5/p.11 |
| HAMD_6 | 早醒评分 | INTEGER | 0–2（见定稿 D5） | 同上 | F9.6/p.11 |
| HAMD_7 | 工作和兴趣评分 | INTEGER | 0–4 | 同上 | F9.7/p.11 |
| HAMD_8 | 阻滞评分 | INTEGER | 0–4 | 同上 | F9.8/p.11 |
| HAMD_9 | 激越评分 | INTEGER | 0–4 | 同上 | F9.9/p.11 |
| HAMD_10 | 精神性焦虑评分 | INTEGER | 0–4 | 同上 | F9.10/p.11 |
| HAMD_11 | 躯体性焦虑评分 | INTEGER | 0–4 | 同上 | F9.11/p.11 |
| HAMD_12 | 胃肠道症状评分 | INTEGER | 0–2（见定稿 D5） | 同上 | F9.12/p.11 |
| HAMD_13 | 全身症状评分 | INTEGER | 0–2（见定稿 D5） | 同上 | F9.13/p.11 |
| HAMD_14 | 性症状评分 | INTEGER | 0–2（见定稿 D5） | 同上 | F9.14/p.11 |
| HAMD_15 | 疑病评分 | INTEGER | 0–4 | 同上 | F9.15/p.11 |
| HAMD_16 | 体重减轻评分 | INTEGER | 0–2（见定稿 D5） | 同上 | F9.16/p.11 |
| HAMD_17 | 自知力评分 | INTEGER | 0–2（见定稿 D5） | 同上 | F9.17/p.11 |
| HAMD_TOTAL | HAMD总分 | REAL | 17 项求和，0–52 分 | 17项完成后计算 | F9/p.10–11 |
| HAMA_1 | 焦虑心境评分 | INTEGER | 0–4 | 完成HAMA时必填 | F10.1/p.11 |
| HAMA_2 | 紧张评分 | INTEGER | 0–4 | 同上 | F10.2/p.11 |
| HAMA_3 | 害怕评分 | INTEGER | 0–4 | 同上 | F10.3/p.11 |
| HAMA_4 | 失眠评分 | INTEGER | 0–4 | 同上 | F10.4/p.11 |
| HAMA_5 | 认知功能评分 | INTEGER | 0–4 | 同上 | F10.5/p.11 |
| HAMA_6 | 抑郁心境评分 | INTEGER | 0–4 | 同上 | F10.6/p.11–12 |
| HAMA_7 | 躯体性焦虑（肌肉系统）评分 | INTEGER | 0–4 | 同上 | F10.7/p.12 |
| HAMA_8 | 躯体性焦虑（感觉系统）评分 | INTEGER | 0–4 | 同上 | F10.8/p.12 |
| HAMA_9 | 心血管系统症状评分 | INTEGER | 0–4 | 同上 | F10.9/p.12 |
| HAMA_10 | 呼吸系统症状评分 | INTEGER | 0–4 | 同上 | F10.10/p.12 |
| HAMA_11 | 胃肠道症状评分 | INTEGER | 0–4 | 同上 | F10.11/p.12 |
| HAMA_12 | 生殖泌尿系统症状评分 | INTEGER | 0–4 | 同上 | F10.12/p.12 |
| HAMA_13 | 植物神经系统症状评分 | INTEGER | 0–4 | 同上 | F10.13/p.12 |
| HAMA_14 | 会谈时行为表现评分 | INTEGER | 0–4 | 同上；原表编号F.14 | F.14/p.12 |
| HAMA_TOTAL | HAMA总分 | REAL | 0–56，按规则计算 | 14项完成后计算 | p.11–12 |
| GDS_1 | 生活基本满意 | TEXT | 1是，0否；反序：答“否”记 1 分、答“是”记 0 分；原始答案与得分分开保存 | 完成GDS时必填 | H7-1/p.23 |
| GDS_2 | 放弃许多爱好与兴趣 | TEXT | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 | 完成GDS时必填 | H7-2/p.23 |
| GDS_3 | 觉得生活空虚 | TEXT | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 | 完成GDS时必填 | H7-3/p.23 |
| GDS_4 | 感到厌倦 | TEXT | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 | 完成GDS时必填 | H7-4/p.23 |
| GDS_5 | 大部分时间精力充沛 | TEXT | 1是，0否；反序：答“否”记 1 分、答“是”记 0 分；原始答案与得分分开保存 | 完成GDS时必填 | H7-5/p.23 |
| GDS_6 | 害怕有不幸的事发生 | TEXT | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 | 完成GDS时必填 | H7-6/p.23 |
| GDS_7 | 大部分时间感到幸福 | TEXT | 1是，0否；反序：答“否”记 1 分、答“是”记 0 分；原始答案与得分分开保存 | 完成GDS时必填 | H7-7/p.23 |
| GDS_8 | 经常感到孤立无援 | TEXT | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 | 完成GDS时必填 | H7-8/p.23 |
| GDS_9 | 宁愿在家而不做新鲜事 | TEXT | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 | 完成GDS时必填 | H7-9/p.23 |
| GDS_10 | 记忆力比以前差 | TEXT | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 | 完成GDS时必填 | H7-10/p.23 |
| GDS_11 | 现在活着很开心 | TEXT | 1是，0否；反序：答“否”记 1 分、答“是”记 0 分；原始答案与得分分开保存 | 完成GDS时必填 | H7-11/p.23 |
| GDS_12 | 觉得这样活着毫无意义 | TEXT | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 | 完成GDS时必填 | H7-12/p.23 |
| GDS_13 | 觉得生活充满活力 | TEXT | 1是，0否；反序：答“否”记 1 分、答“是”记 0 分；原始答案与得分分开保存 | 完成GDS时必填 | H7-13/p.23 |
| GDS_14 | 觉得处境毫无希望 | TEXT | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 | 完成GDS时必填 | H7-14/p.23 |
| GDS_15 | 觉得大多数人比自己强得多 | TEXT | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 | 完成GDS时必填 | H7-15/p.23 |
| GDS_TOTAL | GDS总分 | INTEGER | 0–15 | 15题完成后计算 | H7-16/p.23 |
| SCENARIO_COG_1 | 张亮注意/记忆困难程度 | INTEGER | 1没有，2轻微，3中等，4严重，5非常严重 | 完成情景题时必填 | H16认知-1/p.31 |
| SCENARIO_COG_3 | 刘军注意/记忆困难程度 | INTEGER | 1–5同上 | 同上 | H16认知-3/p.31 |
| SCENARIO_COG_4 | 李伟注意/记忆困难程度 | INTEGER | 1–5同上 | 同上 | H16认知-4/p.31 |
| SCENARIO_MOOD_1 | 唐静悲伤/消沉/抑郁程度 | INTEGER | 1没有，2轻微，3中等，4严重，5非常严重 | 完成情景题时必填 | H16情绪-1/p.32 |
| SCENARIO_MOOD_2 | 李峰悲伤/消沉/抑郁程度 | INTEGER | 1–5同上 | 同上 | H16情绪-2/p.32 |
| SCENARIO_MOOD_3 | 郑波悲伤/消沉/抑郁程度 | INTEGER | 1–5同上 | 同上 | H16情绪-3/p.32 |

## 2. 条件跳转表

规则表达采用 `字段编码 运算符 值 → 动作 → 目标字段编码`；下表列出的触发值满足时显示目标字段；同一父字段的其他有效选项均跳过/隐藏其条件子项，且不要求答案。若上游答案改为不触发，未提交的子项答案清空，已提交记录保留历史版本。

| 条件表达式 | 动作 | 目标字段编码 | 说明/原表出处 |
|---|---|---|---|
| `CONSENT_SIGNED = 1` | 显示并必填 | CONSENT_SUBJECT_SIGN, CONSENT_SUBJECT_DATE, CONSENT_INVESTIGATOR_SIGN, CONSENT_INVESTIGATOR_DATE | 知情同意签署后记录双方签名日期，p.2 |
| `GENERAL_A7_OCCUPATION = 5` | 显示并在提交时必填 | GENERAL_A7_OTHER | 切换职业后清空说明，p.3 |
| `GENERAL_A9_1_LIVING = 2` | 显示 | GENERAL_A9_2_CORESIDENTS | 与家人同住时询问同住人员，A9.1–A9.2/p.3 |
| `GENERAL_A9_2_CORESIDENTS contains 5` | 显示 | GENERAL_A9_2_OTHER | 原表“其他”无单独说明格，字段为设计补充，待 D/B 确认 |
| `PAST_B1_CVD = 1` | 显示 | PAST_B1_1_CVD_YEARS 至 PAST_B1_5_CVD_ACUTE_COG | B1/p.4 |
| `PAST_B2_HTN = 1` | 显示 | PAST_B2_1_HTN_YEARS 至 PAST_B2_5_HTN_STABLE | B2/p.4 |
| `PAST_B3_DIABETES = 1` | 显示 | PAST_B3_1_DIAB_YEARS 至 PAST_B3_3_DIAB_STABLE | B3/p.4 |
| `PAST_B4_CAD = 1` | 显示 | PAST_B4_1_CAD_YEARS 至 PAST_B4_4_HEART_FAILURE | B4/p.4 |
| `PAST_B5_HYPERLIPID = 1` | 显示 | PAST_B5_1_HYPERLIPID_YEARS 至 PAST_B5_3_HYPERLIPID_STABLE | B5/p.5 |
| `PAST_B6_ANEMIA = 1` | 显示 | PAST_B6_1_ANEMIA_YEARS 至 PAST_B6_3_ANEMIA_STABLE | 原表子题号CB.1–CB.3，p.5 |
| `PAST_B7_CO = 1` | 显示 | PAST_B7_1_CO_YEARS 至 PAST_B7_3_CO_WORSEN_COG | B7/p.5 |
| `PAST_B8_ANESTHESIA = 1` | 显示 | PAST_B8_1_ANESTHESIA_YEARS 至 PAST_B8_3_ANESTHESIA_WORSEN_COG | B8/p.5 |
| `PAST_B9_THYROID = 1` | 显示 | PAST_B9_1_THYROID_YEARS 至 PAST_B9_4_THYROID_WORSEN_COG | B9/p.5 |
| `PAST_B10_HEAD_INJURY = 1` | 显示 | PAST_B10_1_HEAD_INJURY_YEARS 至 PAST_B10_3_HEAD_INJURY_WORSEN_COG | B10/p.5–6 |
| `PAST_B11_DEMENTIA_FH = 1` | 显示 | PAST_B11_1_FIRST_DEGREE_COUNT, PAST_B11_2_SECOND_DEGREE_COUNT | B11/p.6 |
| `PAST_B12_MRI_CONTRA = 2` | 显示，选填 | PAST_B12_DETAILS | 选“有”时补充情况，p.6 |
| `PERSONAL_C1_SMOKING = 1` | 显示 | PERSONAL_C1_1_SMOKING_YEARS, PERSONAL_C1_2_CIGARETTES_DAY, PERSONAL_C1_3_QUIT_SMOKING | C1/p.6 |
| `PERSONAL_C1_3_QUIT_SMOKING = 1` | 显示 | PERSONAL_C1_4_QUIT_SMOKING_YEARS | C1.3–C1.4/p.6 |
| `PERSONAL_C2_ALCOHOL_HISTORY = 1` | 显示 | PERSONAL_C2_1_RED_WINE, PERSONAL_C2_1_BAIJIU, PERSONAL_C2_1_BEER, PERSONAL_C2_2_ALCOHOL_YEARS, PERSONAL_C2_3_QUIT_ALCOHOL | C2/p.6 |
| `PERSONAL_C2_3_QUIT_ALCOHOL = 1` | 显示 | PERSONAL_C2_3_1_QUIT_ALCOHOL_YEARS | C2.3.1/p.6 |
| `PERSONAL_C3_2_DRINKS = 1` | 显示 | PERSONAL_C3_2_1_DRINK_FREQ | C3.2/p.6；频率含“从不”时给一致性提示，不自动改写 C3.2（定稿 D3） |
| `PERSONAL_C3_3_TEA = 1` | 显示 | PERSONAL_C3_3_1_TEA_FREQ | C3.3/p.6 |
| `PERSONAL_C3_4_COFFEE = 1` | 显示 | PERSONAL_C3_4_1_COFFEE_FREQ | C3.4/p.7 |
| `PERSONAL_C3_5_FISH = 1` | 显示 | PERSONAL_C3_5_1_FISH_FREQ | C3.5/p.7 |
| `BIO_I1_MRI_DONE = 1` | 显示 | BIO_I1_1_HIPPOCAMPAL_ATROPHY, BIO_I1_2_2_FRONTOTEMPORAL, BIO_I1_2_3_OTHER_ATROPHY | I1/p.33；题号层级按定稿 D7 处理，字段编码不变 |
| `BIO_I1_1_HIPPOCAMPAL_ATROPHY = 1` | 显示 | BIO_I1_1_2_HIPPOCAMPAL_GRADE, BIO_I1_1_3_HIPPOCAMPAL_SIDE | I1.1/p.33 |
| `BIO_I1_2_2_FRONTOTEMPORAL = 1` | 显示 | BIO_I1_2_2_1_ASYMMETRIC, BIO_I1_2_2_2_STEPPED | I1.2.2/p.33 |
| `BIO_I1_2_3_OTHER_ATROPHY = 1` | 显示并必填 | BIO_I1_2_3_OTHER_SITE | I1.2.3/p.33 |
| `BIO_I2_ABETA_PET_DONE = 1` | 显示 | BIO_I2_ABETA_PET_ABNORMAL | I2/p.33 |
| `BIO_I3_TAU_PET_DONE = 1` | 显示 | BIO_I3_TAU_PET_ABNORMAL | I3/p.33 |
| `BIO_I6_APOE_DONE = 1` | 显示 | BIO_I6_APOE_RESULT | I6/p.33；结果已知时填写，字段可空 |
| `BIO_PLASMA_AD_DONE = 1` | 显示 | BIO_PLASMA_AD_RESULT | 原题号“17”/p.33；结果可空 |
| `GDS_1…GDS_15` 全部有值 | 计算 | GDS_TOTAL | 15 题完成后计算，页面由 D 实现 |

## 3. 字段编码表

编码规则：大写英文模块前缀 + 原题号/子题号；自由文本和汇总值使用语义名。以下逐字段列出与数据字典一致的编码。固定选项存储稳定整数，标签仅用于显示；多选答案依 C 约定以逗号分隔编码（如 `1,3,5`）。
| 模块 | 原题号 | 中文字段名 | 字段编码 | 选项文字与存储值/单位 |
|---|---|---|---|---|
| 知情同意 | 基线表p.2；映射C `consent_signed` | 知情同意状态 | `CONSENT_SIGNED` | 0未签署，1已签署 |
| 知情同意 | 基线表p.2 | 受访者签名 | `CONSENT_SUBJECT_SIGN` | 签名文本 |
| 知情同意 | 基线表p.2 | 受访者签署日期 | `CONSENT_SUBJECT_DATE` | YYYY-MM-DD |
| 知情同意 | 基线表p.2 | 主试签名 | `CONSENT_INVESTIGATOR_SIGN` | 签名文本 |
| 知情同意 | 基线表p.2 | 主试签署日期 | `CONSENT_INVESTIGATOR_DATE` | YYYY-MM-DD |
| 一般资料 | 封面p.1 | 患者姓名 | `GENERAL_NAME` | 文本 |
| 一般资料 | 封面p.1 | 身份证号码 | `GENERAL_ID_CARD` | 原表18位格 |
| 一般资料 | 封面p.1 | 地址 | `GENERAL_ADDRESS` | 文本 |
| 一般资料 | 封面p.1 | 研究者姓名 | `GENERAL_RESEARCHER` | 文本 |
| 一般资料 | 封面p.1 | 开始日期 | `GENERAL_START_DATE` | YYYY-MM-DD |
| 一般资料 | 封面p.1 | 诊断 | `GENERAL_DIAGNOSIS` | 文本 |
| 一般资料 | 封面p.1 | 备注 | `GENERAL_REMARK` | 文本 |
| 一般资料 | A1/p.3；C `t_patient.gender` | 性别 | `GENERAL_A1_GENDER` | 1男，2女 |
| 一般资料 | A2/p.3 | 年龄 | `GENERAL_A2_AGE` | 岁，非负整数；由 A3 实时推算，不落库。2 月 29 日出生者在平年没有对应日期，按 3 月 1 日满岁（2 月 28 日仍算未满），与患者管理模块 `Patient::age` 口径一致；注意与 `QDate::addYears` 的折算差一天 |
| 一般资料 | A3/p.3 | 出生日期 | `GENERAL_A3_BIRTH_DATE` | YYYY-MM-DD |
| 一般资料 | A4/p.3 | 身高 | `GENERAL_A4_HEIGHT` | cm |
| 一般资料 | A5/p.3 | 体重 | `GENERAL_A5_WEIGHT` | kg |
| 一般资料 | A6/p.3 | 受教育年限 | `GENERAL_A6_EDUCATION_YEARS` | 年；建议0–30 |
| 一般资料 | A7/p.3 | 职业 | `GENERAL_A7_OCCUPATION` | 1干部，2工人，3农民，4个体商业人员，5其他（开放填空，注明具体职业；原表仅为空白横线，见定稿 D1） |
| 一般资料 | A7/p.3 | 其他职业 | `GENERAL_A7_OTHER` | 文本 |
| 一般资料 | A7.1/p.3 | 工作性质 | `GENERAL_A7_1_OCCUPATION_TYPE` | 1脑力，2体力，3脑力+体力，4其他 |
| 一般资料 | A8/p.3 | 婚姻状况 | `GENERAL_A8_MARITAL` | 1已婚配偶健在，2未婚，3离异，4丧偶，5再婚 |
| 一般资料 | A9.1/p.3 | 近一年居住安排 | `GENERAL_A9_1_LIVING` | 1独居，2与家人同住 |
| 一般资料 | A9.2/p.3 | 同住人员 | `GENERAL_A9_2_CORESIDENTS` | 多选：1配偶，2子女，3孙子女，4父母，5其他，9 NA |
| 一般资料 | A9.2/p.3；原表未印说明格 | 其他同住人员说明 | `GENERAL_A9_2_OTHER` | 文本 |
| 一般资料 | A9.3/p.3 | 是否有健在兄弟姐妹 | `GENERAL_A9_3_SIBLINGS` | 1无，2有 |
| 一般资料 | A9.4/p.3 | 可获支持的密切朋友数 | `GENERAL_A9_4_FRIENDS` | 1无，2为1–2人，3为3–5人，4为≥6人 |
| 一般资料 | A9.5/p.3 | 与邻居关系 | `GENERAL_A9_5_NEIGHBORS` | 1点头之交，2遇困难稍关心，3有些邻居关心，4大多数关心 |
| 一般资料 | p.3 | 手机号码1 | `GENERAL_PHONE1` | 11 位大陆手机号（1 开头）；只收手机号，不收录座机 |
| 一般资料 | p.3 | 手机号码2 | `GENERAL_PHONE2` | 11 位大陆手机号（1 开头）；只收手机号 |
| 一般资料 | p.3 | 微信号 | `GENERAL_WECHAT` | 文本 |
| 一般资料 | A10/p.3 | 病例来源 | `GENERAL_A10_CASE_SOURCE` | 1社区，2医院 |
| 既往史 | B1/p.4 | 脑血管病史 | `PAST_B1_CVD` | 1是，2否 |
| 既往史 | B1.1/p.4 | 脑血管病患病年限 | `PAST_B1_1_CVD_YEARS` | 年 |
| 既往史 | B1.2/p.4 | 脑血管病类型 | `PAST_B1_2_CVD_TYPE` | 1多发脑梗死，2关键部位梗死，3腔隙性脑梗死/白质变性，4脑出血，5其他 |
| 既往史 | B1.3/p.4 | 脑血管病规律服药 | `PAST_B1_3_CVD_MED` | 1是，2否 |
| 既往史 | B1.4/p.4 | 脑血管病情稳定 | `PAST_B1_4_CVD_STABLE` | 1是，2否 |
| 既往史 | B1.5/p.4 | 脑血管病致急性认知障碍 | `PAST_B1_5_CVD_ACUTE_COG` | 1是，2否 |
| 既往史 | B2/p.4 | 高血压史 | `PAST_B2_HTN` | 1是，2否 |
| 既往史 | B2.1/p.4 | 高血压年限 | `PAST_B2_1_HTN_YEARS` | 年 |
| 既往史 | B2.2/p.4 | 最高血压 | `PAST_B2_2_MAX_BP` | 收缩压/舒张压，mmHg |
| 既往史 | B2.3/p.4 | 高血压规律服药 | `PAST_B2_3_HTN_MED` | 1是，2否 |
| 既往史 | B2.4/p.4 | 平素血压 | `PAST_B2_4_USUAL_BP` | 收缩压/舒张压，mmHg |
| 既往史 | B2.5/p.4 | 血压稳定 | `PAST_B2_5_HTN_STABLE` | 1是，2否 |
| 既往史 | B3/p.4 | 糖尿病史 | `PAST_B3_DIABETES` | 1是，2否 |
| 既往史 | B3.1/p.4 | 糖尿病年限 | `PAST_B3_1_DIAB_YEARS` | 年 |
| 既往史 | B3.2/p.4 | 糖尿病规律服药 | `PAST_B3_2_DIAB_MED` | 1是，2否 |
| 既往史 | B3.3/p.4 | 血糖稳定 | `PAST_B3_3_DIAB_STABLE` | 1是，2否 |
| 既往史 | B4/p.4 | 冠心病史 | `PAST_B4_CAD` | 1是，2否 |
| 既往史 | B4.1/p.4 | 冠心病年限 | `PAST_B4_1_CAD_YEARS` | 年 |
| 既往史 | B4.2/p.4 | 冠心病规律服药 | `PAST_B4_2_CAD_MED` | 1是，2否 |
| 既往史 | B4.3/p.4 | 冠心病稳定 | `PAST_B4_3_CAD_STABLE` | 1是，2否 |
| 既往史 | B4.4/p.4 | 心功能不全 | `PAST_B4_4_HEART_FAILURE` | 1是，2否 |
| 既往史 | B5/p.5 | 高脂血症史 | `PAST_B5_HYPERLIPID` | 1是，2否 |
| 既往史 | B5.1/p.5 | 高脂血症年限 | `PAST_B5_1_HYPERLIPID_YEARS` | 年 |
| 既往史 | B5.2/p.5 | 高脂血症规律服药 | `PAST_B5_2_HYPERLIPID_MED` | 1是，2否 |
| 既往史 | B5.3/p.5 | 高脂血症稳定 | `PAST_B5_3_HYPERLIPID_STABLE` | 1是，2否 |
| 既往史 | B6/p.5 | 贫血史 | `PAST_B6_ANEMIA` | 1是，2否 |
| 既往史 | CB.1/p.5 | 贫血年限 | `PAST_B6_1_ANEMIA_YEARS` | 年 |
| 既往史 | CB.2/p.5 | 贫血规律服药 | `PAST_B6_2_ANEMIA_MED` | 1是，2否 |
| 既往史 | CB.3/p.5 | 贫血稳定 | `PAST_B6_3_ANEMIA_STABLE` | 1是，2否 |
| 既往史 | B7/p.5 | CO中毒史 | `PAST_B7_CO` | 1是，2否 |
| 既往史 | B7.1/p.5 | CO中毒年限 | `PAST_B7_1_CO_YEARS` | 年 |
| 既往史 | B7.2/p.5 | CO中毒致急性认知障碍 | `PAST_B7_2_CO_ACUTE_COG` | 1是，2否 |
| 既往史 | B7.3/p.5 | CO中毒加重原认知障碍 | `PAST_B7_3_CO_WORSEN_COG` | 1是，2否 |
| 既往史 | B8/p.5 | 手术全麻史 | `PAST_B8_ANESTHESIA` | 1是，2否 |
| 既往史 | B8.1/p.5 | 手术全麻年限 | `PAST_B8_1_ANESTHESIA_YEARS` | 年 |
| 既往史 | B8.2/p.5 | 全麻致急性认知障碍 | `PAST_B8_2_ANESTHESIA_ACUTE_COG` | 1是，2否 |
| 既往史 | B8.3/p.5 | 全麻加重原认知障碍 | `PAST_B8_3_ANESTHESIA_WORSEN_COG` | 1是，2否 |
| 既往史 | B9/p.5 | 甲状腺功能异常史 | `PAST_B9_THYROID` | 1是，2否 |
| 既往史 | B9.1/p.5 | 甲状腺异常年限 | `PAST_B9_1_THYROID_YEARS` | 年 |
| 既往史 | B9.2/p.5 | 甲状腺异常规律服药 | `PAST_B9_2_THYROID_MED` | 1是，2否 |
| 既往史 | B9.3/p.5 | 甲状腺异常致急性认知障碍 | `PAST_B9_3_THYROID_ACUTE_COG` | 1是，2否 |
| 既往史 | B9.4/p.5 | 甲状腺异常加重认知障碍 | `PAST_B9_4_THYROID_WORSEN_COG` | 1是，2否 |
| 既往史 | B10/p.5 | 脑外伤史 | `PAST_B10_HEAD_INJURY` | 1是，2否 |
| 既往史 | B10.1/p.5 | 脑外伤年限 | `PAST_B10_1_HEAD_INJURY_YEARS` | 年 |
| 既往史 | B10.2/p.6 | 脑外伤致急性认知障碍 | `PAST_B10_2_HEAD_INJURY_ACUTE_COG` | 1是，2否 |
| 既往史 | B10.3/p.6 | 脑外伤加重认知障碍 | `PAST_B10_3_HEAD_INJURY_WORSEN_COG` | 1是，2否 |
| 既往史 | B11/p.6 | 痴呆家族史 | `PAST_B11_DEMENTIA_FH` | 1是，2否 |
| 既往史 | B11.1/p.6 | 患病一级亲属数 | `PAST_B11_1_FIRST_DEGREE_COUNT` | 人 |
| 既往史 | B11.2/p.6 | 患病二级亲属数 | `PAST_B11_2_SECOND_DEGREE_COUNT` | 人 |
| 既往史 | B12/p.6 | 是否有MRI禁忌 | `PAST_B12_MRI_CONTRA` | 1无，2有 |
| 既往史 | B12/p.6 | 不能做 MRI 的情况说明 | `PAST_B12_DETAILS` | 文本 |
| 既往史 | B13/p.6 | 其他既往史 | `PAST_B13_OTHER` | 文本 |
| 个人史 | C1/p.6 | 吸烟史 | `PERSONAL_C1_SMOKING` | 1是，2否 |
| 个人史 | C1.1/p.6 | 吸烟年限 | `PERSONAL_C1_1_SMOKING_YEARS` | 年 |
| 个人史 | C1.2/p.6 | 每日吸烟量 | `PERSONAL_C1_2_CIGARETTES_DAY` | 支/日 |
| 个人史 | C1.3/p.6 | 是否已戒烟 | `PERSONAL_C1_3_QUIT_SMOKING` | 1是，2否 |
| 个人史 | C1.4/p.6 | 戒烟年限 | `PERSONAL_C1_4_QUIT_SMOKING_YEARS` | 年 |
| 个人史 | C2/p.6 | 饮酒史 | `PERSONAL_C2_ALCOHOL_HISTORY` | 1是，2否 |
| 个人史 | C2.1/p.6 | 红酒日饮酒量 | `PERSONAL_C2_1_RED_WINE` | 两/日 |
| 个人史 | C2.1/p.6 | 白酒日饮酒量 | `PERSONAL_C2_1_BAIJIU` | 两/日 |
| 个人史 | C2.1/p.6 | 啤酒日饮酒量 | `PERSONAL_C2_1_BEER` | 瓶/日 |
| 个人史 | C2.2/p.6 | 饮酒年限 | `PERSONAL_C2_2_ALCOHOL_YEARS` | 年 |
| 个人史 | C2.3/p.6 | 是否已戒酒 | `PERSONAL_C2_3_QUIT_ALCOHOL` | 1是，2否 |
| 个人史 | C2.3.1/p.6 | 戒酒年限 | `PERSONAL_C2_3_1_QUIT_ALCOHOL_YEARS` | 年 |
| 个人史 | C3.1/p.6 | 饮食偏好 | `PERSONAL_C3_1_DIET` | 1素食，2肉食，3普通饮食 |
| 个人史 | C3.2/p.6 | 平时是否饮酒 | `PERSONAL_C3_2_DRINKS` | 1是，2否 |
| 个人史 | C3.2.1/p.6 | 平时饮酒频率 | `PERSONAL_C3_2_1_DRINK_FREQ` | 1每天，2每周多次，3每周一次，4很少，5从不 |
| 个人史 | C3.3/p.6 | 平时是否喝茶 | `PERSONAL_C3_3_TEA` | 1是，2否 |
| 个人史 | C3.3.1/p.6 | 喝茶频率 | `PERSONAL_C3_3_1_TEA_FREQ` | 1每天，2每周多次，3每周一次，4很少，5从不 |
| 个人史 | C3.4/p.7 | 平时是否喝咖啡 | `PERSONAL_C3_4_COFFEE` | 1是，2否 |
| 个人史 | C3.4.1/p.7 | 喝咖啡频率 | `PERSONAL_C3_4_1_COFFEE_FREQ` | 1每天，2每周多次，3每周一次，4很少，5从不 |
| 个人史 | C3.5/p.7 | 平时是否吃鱼 | `PERSONAL_C3_5_FISH` | 1是，2否 |
| 个人史 | C3.5.1/p.7 | 吃鱼频率 | `PERSONAL_C3_5_1_FISH_FREQ` | 1每天，2每周多次，3每周一次，4很少，5从不 |
| SCD-Q9 | D1/p.7 | 认为自己有记忆问题 | `SCD_Q9_1` | 1是，2否 |
| SCD-Q9 | D2/p.7 | 回忆3–5天前对话困难 | `SCD_Q9_2` | 1是，2否 |
| SCD-Q9 | D3/p.7 | 认为近两年有记忆问题 | `SCD_Q9_3` | 1是，2否 |
| SCD-Q9 | D4/p.7 | 忘记重要日期频率 | `SCD_Q9_4` | 1经常，2偶尔，3从未 |
| SCD-Q9 | D5/p.7 | 忘记常用号码频率 | `SCD_Q9_5` | 1经常，2偶尔，3从未 |
| SCD-Q9 | D6/p.7 | 容易忘记要做/要说的事 | `SCD_Q9_6` | 1是，2否 |
| SCD-Q9 | D7/p.7 | 到商店忘记要买什么频率 | `SCD_Q9_7` | 1经常，2偶尔，3从未 |
| SCD-Q9 | D8/p.7 | 认为记忆力比5年前差 | `SCD_Q9_8` | 1是，2否 |
| SCD-Q9 | D9/p.7 | 越来越记不住物品放置处 | `SCD_Q9_9` | 1是，2否 |
| SCD-Q9 | p.7评分说明 | SCD-Q9总分 | `SCD_Q9_TOTAL` | 0–9（是=1/否=0；经常=1/偶尔=0.5/从未=0，见定稿 D4） |
| 现病史 | p.13 | 主诉 | `HISTORY_CHIEF_COMPLAINT` | 文本 |
| 现病史 | p.13 | 现病史概述 | `HISTORY_CURRENT` | 文本 |
| 现病史 | p.13 | 认知障碍表现举例 | `HISTORY_COG_EXAMPLE` | 文本 |
| 现病史 | p.13 | 痴呆精神行为症状 | `HISTORY_BPSD` | 文本 |
| 化验检查 | G1/p.13 | 梅毒抗体阳性 | `LAB_G1_SYPHILIS` | 1是/阳性，2否，3未查 |
| 化验检查 | G2/p.13 | 同型半胱氨酸异常 | `LAB_G2_HCY` | 1是，2否，3未查 |
| 化验检查 | G3/p.13 | 叶酸缺乏 | `LAB_G3_FOLATE` | 1是，2否，3未查 |
| 化验检查 | G4/p.13 | 血清维生素B12降低 | `LAB_G4_B12` | 1是，2否，3未查 |
| 化验检查 | G5/p.13 | 甲状腺激素异常 | `LAB_G5_THYROID` | 1是，2否，3未查 |
| 化验检查 | G6/p.13 | 血红蛋白低下 | `LAB_G6_HEMOGLOBIN` | 1是，2否，3未查 |
| 生物标记物 | I1/p.33 | 是否做临床序列MRI | `BIO_I1_MRI_DONE` | 1是，2否 |
| 生物标记物 | I1.1/p.33 | 是否海马萎缩 | `BIO_I1_1_HIPPOCAMPAL_ATROPHY` | 1是，2否 |
| 生物标记物 | I1.1.2/p.33 | 海马萎缩程度 | `BIO_I1_1_2_HIPPOCAMPAL_GRADE` | 1轻度，2中度，3重度 |
| 生物标记物 | I1.1.3/p.33 | 海马萎缩较重侧 | `BIO_I1_1_3_HIPPOCAMPAL_SIDE` | 1左，2右，3大致相同 |
| 生物标记物 | I1.2.2/p.33 | 是否额颞叶萎缩 | `BIO_I1_2_2_FRONTOTEMPORAL` | 1是，2否 |
| 生物标记物 | I1.2.2.1/p.33 | 额颞叶是否非对称萎缩 | `BIO_I1_2_2_1_ASYMMETRIC` | 1是，2否 |
| 生物标记物 | I1.2.2.2/p.33 | 是否阶梯性萎缩 | `BIO_I1_2_2_2_STEPPED` | 1是，2否 |
| 生物标记物 | I1.2.3/p.33 | 是否其他部位萎缩 | `BIO_I1_2_3_OTHER_ATROPHY` | 1是，2否 |
| 生物标记物 | I1.2.3/p.33 | 其他萎缩部位 | `BIO_I1_2_3_OTHER_SITE` | 文本 |
| 生物标记物 | I2/p.33 | 是否做Aβ-PET | `BIO_I2_ABETA_PET_DONE` | 1是，2否 |
| 生物标记物 | I2/p.33 | Aβ-PET是否异常 | `BIO_I2_ABETA_PET_ABNORMAL` | 1是，2否 |
| 生物标记物 | I3/p.33 | 是否做tau-PET | `BIO_I3_TAU_PET_DONE` | 1是，2否 |
| 生物标记物 | I3/p.33 | tau-PET是否异常 | `BIO_I3_TAU_PET_ABNORMAL` | 1是，2否 |
| 生物标记物 | I4/p.33 | 是否做脑脊液Aβ与Tau检查 | `BIO_I4_CSF_DONE` | 1是，2否 |
| 生物标记物 | I5/p.33 | 是否做AD相关尿检查 | `BIO_I5_URINE_DONE` | 1是，2否 |
| 生物标记物 | I6/p.33 | 是否做APOE ε4检查 | `BIO_I6_APOE_DONE` | 1是，2否 |
| 生物标记物 | I6/p.33 | APOE ε4检查结果 | `BIO_I6_APOE_RESULT` | 原表称具体数值，值域待核 |
| 生物标记物 | p.33 | 是否做血浆AD标记物检查 | `BIO_PLASMA_AD_DONE` | 1是，2否 |
| 生物标记物 | p.33 | 血浆AD标记物结果 | `BIO_PLASMA_AD_RESULT` | 文本直存，单位按报告原文录入（见定稿 D8） |
| HAMD | F9.1/p.10 | 忧郁情绪评分 | `HAMD_1` | 0–4 |
| HAMD | F9.2/p.10 | 有罪感评分 | `HAMD_2` | 0–4 |
| HAMD | F9.3/p.10 | 自杀评分 | `HAMD_3` | 0–4 |
| HAMD | F9.4/p.10 | 入睡困难评分 | `HAMD_4` | 0–2 |
| HAMD | F9.5/p.11 | 睡眠不深评分 | `HAMD_5` | 0–2（见定稿 D5） |
| HAMD | F9.6/p.11 | 早醒评分 | `HAMD_6` | 0–2（见定稿 D5） |
| HAMD | F9.7/p.11 | 工作和兴趣评分 | `HAMD_7` | 0–4 |
| HAMD | F9.8/p.11 | 阻滞评分 | `HAMD_8` | 0–4 |
| HAMD | F9.9/p.11 | 激越评分 | `HAMD_9` | 0–4 |
| HAMD | F9.10/p.11 | 精神性焦虑评分 | `HAMD_10` | 0–4 |
| HAMD | F9.11/p.11 | 躯体性焦虑评分 | `HAMD_11` | 0–4 |
| HAMD | F9.12/p.11 | 胃肠道症状评分 | `HAMD_12` | 0–2（见定稿 D5） |
| HAMD | F9.13/p.11 | 全身症状评分 | `HAMD_13` | 0–2（见定稿 D5） |
| HAMD | F9.14/p.11 | 性症状评分 | `HAMD_14` | 0–2（见定稿 D5） |
| HAMD | F9.15/p.11 | 疑病评分 | `HAMD_15` | 0–4 |
| HAMD | F9.16/p.11 | 体重减轻评分 | `HAMD_16` | 0–2（见定稿 D5） |
| HAMD | F9.17/p.11 | 自知力评分 | `HAMD_17` | 0–2（见定稿 D5） |
| HAMD | F9/p.10–11 | HAMD总分 | `HAMD_TOTAL` | 17 项求和，0–52 分 |
| HAMA | F10.1/p.11 | 焦虑心境评分 | `HAMA_1` | 0–4 |
| HAMA | F10.2/p.11 | 紧张评分 | `HAMA_2` | 0–4 |
| HAMA | F10.3/p.11 | 害怕评分 | `HAMA_3` | 0–4 |
| HAMA | F10.4/p.11 | 失眠评分 | `HAMA_4` | 0–4 |
| HAMA | F10.5/p.11 | 认知功能评分 | `HAMA_5` | 0–4 |
| HAMA | F10.6/p.11–12 | 抑郁心境评分 | `HAMA_6` | 0–4 |
| HAMA | F10.7/p.12 | 躯体性焦虑（肌肉系统）评分 | `HAMA_7` | 0–4 |
| HAMA | F10.8/p.12 | 躯体性焦虑（感觉系统）评分 | `HAMA_8` | 0–4 |
| HAMA | F10.9/p.12 | 心血管系统症状评分 | `HAMA_9` | 0–4 |
| HAMA | F10.10/p.12 | 呼吸系统症状评分 | `HAMA_10` | 0–4 |
| HAMA | F10.11/p.12 | 胃肠道症状评分 | `HAMA_11` | 0–4 |
| HAMA | F10.12/p.12 | 生殖泌尿系统症状评分 | `HAMA_12` | 0–4 |
| HAMA | F10.13/p.12 | 植物神经系统症状评分 | `HAMA_13` | 0–4 |
| HAMA | F.14/p.12 | 会谈时行为表现评分 | `HAMA_14` | 0–4 |
| HAMA | p.11–12 | HAMA总分 | `HAMA_TOTAL` | 0–56，按规则计算 |
| GDS | H7-1/p.23 | 生活基本满意 | `GDS_1` | 1是，0否；反序：答“否”记 1 分、答“是”记 0 分；原始答案与得分分开保存 |
| GDS | H7-2/p.23 | 放弃许多爱好与兴趣 | `GDS_2` | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 |
| GDS | H7-3/p.23 | 觉得生活空虚 | `GDS_3` | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 |
| GDS | H7-4/p.23 | 感到厌倦 | `GDS_4` | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 |
| GDS | H7-5/p.23 | 大部分时间精力充沛 | `GDS_5` | 1是，0否；反序：答“否”记 1 分、答“是”记 0 分；原始答案与得分分开保存 |
| GDS | H7-6/p.23 | 害怕有不幸的事发生 | `GDS_6` | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 |
| GDS | H7-7/p.23 | 大部分时间感到幸福 | `GDS_7` | 1是，0否；反序：答“否”记 1 分、答“是”记 0 分；原始答案与得分分开保存 |
| GDS | H7-8/p.23 | 经常感到孤立无援 | `GDS_8` | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 |
| GDS | H7-9/p.23 | 宁愿在家而不做新鲜事 | `GDS_9` | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 |
| GDS | H7-10/p.23 | 记忆力比以前差 | `GDS_10` | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 |
| GDS | H7-11/p.23 | 现在活着很开心 | `GDS_11` | 1是，0否；反序：答“否”记 1 分、答“是”记 0 分；原始答案与得分分开保存 |
| GDS | H7-12/p.23 | 觉得这样活着毫无意义 | `GDS_12` | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 |
| GDS | H7-13/p.23 | 觉得生活充满活力 | `GDS_13` | 1是，0否；反序：答“否”记 1 分、答“是”记 0 分；原始答案与得分分开保存 |
| GDS | H7-14/p.23 | 觉得处境毫无希望 | `GDS_14` | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 |
| GDS | H7-15/p.23 | 觉得大多数人比自己强得多 | `GDS_15` | 1是，0否；正序：答“是”记 1 分、答“否”记 0 分 |
| GDS | H7-16/p.23 | GDS总分 | `GDS_TOTAL` | 0–15 |
| 情景题-认知 | H16认知-1/p.31 | 张亮注意/记忆困难程度 | `SCENARIO_COG_1` | 1没有，2轻微，3中等，4严重，5非常严重 |
| 情景题-认知 | H16认知-3/p.31 | 刘军注意/记忆困难程度 | `SCENARIO_COG_3` | 1–5同上 |
| 情景题-认知 | H16认知-4/p.31 | 李伟注意/记忆困难程度 | `SCENARIO_COG_4` | 1–5同上 |
| 情景题-情绪 | H16情绪-1/p.32 | 唐静悲伤/消沉/抑郁程度 | `SCENARIO_MOOD_1` | 1没有，2轻微，3中等，4严重，5非常严重 |
| 情景题-情绪 | H16情绪-2/p.32 | 李峰悲伤/消沉/抑郁程度 | `SCENARIO_MOOD_2` | 1–5同上 |
| 情景题-情绪 | H16情绪-3/p.32 | 郑波悲伤/消沉/抑郁程度 | `SCENARIO_MOOD_3` | 1–5同上 |

## 4. 与 C/B/E 的接口约定

- C 的字典例子中 GDS 编码使用 C 字典示例 `GDS_1` 至 `GDS_15`；每题条目定义写入 `t_item_def.item_code`。原表题号 H7-1 至 H7-15 保留在 `item_no` 中，不拼入编码。
- GDS 保留原始答案（`1`=是、`2`=否）存入 `answer_code`，折算得分存入 `answer_score`；得分方向作为题目定义元数据，不在 UI 把反向题选项顺序倒置。正序 10 题、反序 5 题的归属见第 5 节定稿 D6。
- C 的 `t_scale_answer.answer_code` 多选逗号分隔；`GENERAL_A9_2_CORESIDENTS` 使用该约定。单选以字符串编码存储（如“1”），数字答案写 `answer_num`，文本写 `answer_text`，评分写 `answer_score`；字段编码均为 `item_code`。
- GDS 由 D 实现。按 v1.0.0 使用字符串选项码，答是存 "1"，答否存 "0"。题分与总分另存数字，保留原答。
- 原始文件：`docs/project-overview/实践项目 AD量表原始表格/AD量表/1_AD临床前期SCD筛查量表-基线期-加上情景选择题.pdf`（印刷 p.3/5/6/7）。操作评分依据：同目录 `4.最新量表操作说明修订版.pdf`（F9 HAMD / F10 HAMA / H7 GDS）。

## 5. 待确认口径定稿（2026-12-09）

原列 8 项“待医学/项目负责人确认”口径已逐项核对原始量表与操作说明。其中 6 项可从原表直接判定，2 项为开放填写或原表未提供的信息——后者给出不阻塞开发的工程约定，并保留医学签核入口。定稿后页面与字典按本表实现，不再标“待核”。

| 编号 | 事项 | 定稿结论 | 依据与处理 |
|---|---|---|---|
| D1 | A7 第 5 职业选项 | 第 5 项为**开放填空**（原表印为“5. ______”未给文字）。编码固定为 `5`，标签“其他（请注明）”；填写内容另存文本，不新增枚举值 | 基线表 p.3 原页：A7 第 5 项后为空白横线，无印字。字段字典 A7 值域由“1–5”改为“1–4 + 5 其他（开放填写）” |
| D2 | B6 的 CB 子题编号 | 保留原表编号 `CB.1/CB.2/CB.3` 作为 `item_no`，字段编码沿用 `PAST_B6_1_ANEMIA_YEARS` 等不改名 | 基线表 p.5 原页印为“CB.1 患贫血□年 / CB.2 是否规律服药 / CB.3 贫血病情是否稳定”，非笔误。字段编码按稳定业务编码规则另行命名，与原表题号分离 |
| D3 | 饮酒频率“从不”与触发冲突 | C3.2 选“是”时显示 C3.2.1 频率题；频率题保留“从不”选项（编码 5），仅当选择“从不”时给出一致性提示（非阻断），不自动改写 C3.2 | 基线表 p.6 原页：C3.2“平时是否饮酒 1是 2否。如果是，C3.2.1 频率为 1每天 2每周多次 3每周一次 4很少 5从不”。原表即含“从不”，属文字设计瑕疵；按“不擅自修订原表选项”原则保留，由提示层缓解 |
| D4 | SCD-Q9 评分文字“否”/“从未” | 频率题（D4/D5/D7）：`1`=经常记 1 分、`2`=偶尔记 0.5 分、`3`=从未记 0 分；是非题：`1`=是记 1 分、`2`=否记 0 分；总分 0–9 | 基线表 p.7 原页注：“参考评分标准：是 1 分，否 0 分；经常 1 分，偶尔 0.5 分，否 0 分”。原表第二个“否”为印刷笔误，对应频率题选项“从未”；按选项字面取“从未=0 分”，与 `ScaleLibrary.cpp` 现有实现一致 |
| D5 | HAMD 分值锚点与总分口径 | 17 项：9 项 0–4 分、8 项 0–2 分（见下）；总分 = 17 项之和（0–52）；参考值 <7 正常、≥7 可能抑郁、≥17 肯定抑郁、≥24 严重抑郁 | 操作说明 F9：大部分项目 0–4（0 无/1 轻度/2 中度/3 重度/4 极重度），少数 0–2（0 无/1 轻中度/2 重度）；逐项文字锚点见 F9 正文。0–2 的 8 项为 HAMD_4/5/6/12/13/14/16/17（入睡困难、睡眠不深、早醒、胃肠道、全身、性症状、体重减轻、自知力） |
| D6 | GDS 正反向题方向 | 反序 5 题：`GDS_1/5/7/11/13`（答“否”记 1 分）；正序 10 题：其余（答“是”记 1 分）；总分 0–15，界值 0–4 正常/5–8 轻度/9–11 中度/12–15 重度 | 操作说明 H7：15 条目中 5 条反序（回答“否”表示抑郁存在）、10 条正序；反序组与第 1、3 节原标注完全吻合，仅原标注未写明得分方向，本次补全 |
| D7 | MRI 萎缩题号层级 | 保留 `BIO_I1_1`（海马萎缩）与 `BIO_I1_2`（额颞叶萎缩）作为 I1 下并列二级题；`I1.2.2` 视为原表编号笔误，映射为 `BIO_I1_2` 的子项；`BIO_I1_2_3_OTHER_ATROPHY` 为其后的独立二级题。字段编码不变，仅 `item_no` 保留原表编号 | 基线表 p.33 在 I1.1.3 后直接列出 I1.2.2。保留原表题号，具体条件见第 2 节。 |
| D8 | 血浆标记物原题号/结果单位 | 原题号“17”保留在 `item_no` 并标“原表编号疑似误植”；结果字段 `BIO_PLASMA_AD_RESULT` 用 `answer_text`，单位不预设、按报告原文录入（如“6.5 pg/mL”） | 基线表 p.33 仅注明“如果知道了结果”，未给单位。第五阶段按公共字段核对。 |

**签核说明：** D1、D3、D4 属原表印刷瑕疵/开放填写，按上表执行即为尊重原表；D5、D6 的操作说明依据充分，可按此实现。D7、D8 的公共字段在第五阶段核对。 `BIO_I6_APOE_RESULT` 值域仍标“待核”，按文本直存处理，不在本次 8 项内。若医学负责人对任一分值锚点或方向有异议，只需改量表定义（`ScaleLibrary.cpp` / GDS 元数据），界面与落库结构不变。
