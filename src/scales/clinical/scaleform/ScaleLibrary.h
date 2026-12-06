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
 *  - 原表未确认的口径写入 scoreNote，不在代码里替医学结论做决定。
 *
 * 第四阶段先交付 SCD-Q9；HAMD / HAMA / GDS / 既往史 / 个人史按同一结构补充。
 */
QList<ScaleDefinition> availableScales();
ScaleDefinition scdq9Definition();

} // namespace clinical

#endif // SCALELIBRARY_H
