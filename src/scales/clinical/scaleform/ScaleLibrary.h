#ifndef SCALELIBRARY_H
#define SCALELIBRARY_H

#include "ScaleDefinition.h"

#include <QList>

namespace clinical {

/*!
 * 量表定义库。
 *
 * 每个量表一份定义，全部由原始基线表字段字典派生：
 *  - 字段编码、题号、选项文字取自 docs/system-design/D-临床字段设计.md；
 *  - 分值取自 docs/requirements/D-临床量表需求.md 记录的原始评分说明；
 *  - 评分口径以 docs/system-design/D-临床字段设计.md 定稿 D1–D8 为准，
 *    scoreNote 记录依据与来源；口径调整只需改定义，不改界面与落库结构。
 *
 * 第四阶段包含 SCD-Q9、既往史、个人史、HAMD 和 HAMA。
 */
QList<ScaleDefinition> availableScales();
ScaleDefinition scdq9Definition();
ScaleDefinition pastHistoryDefinition();
ScaleDefinition personalHistoryDefinition();
ScaleDefinition hamdDefinition();
ScaleDefinition hamaDefinition();

} // namespace clinical

#endif // SCALELIBRARY_H
