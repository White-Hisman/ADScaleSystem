#pragma once

#include "NeuropsychScoring.h"
#include "ui/forms/FieldEditors.h"
#include "ui/forms/PagedForm.h"
#include <QSignalBlocker>

namespace ads::neuropsych {

// 两个录入入口使用同一计分规则。只响应编辑，不改动已提交的历史记录。
inline void bindMmseTotal(PagedFormView *form)
{
    if (form->scaleCode() != "mmse") return;
    QObject::connect(form, &PagedFormView::answersEdited, form, [form] {
        auto *sheet = form->sheet();
        const int index = sheet->indexOf("total");
        auto *row = form->rowOf("total");
        if (!row || index < 0) return;
        if (!recalculateDerived(form->scaleCode(), sheet))
            sheet->clearAnswerAt(index);
        const QSignalBlocker block(row);
        row->setAnswer(sheet->answerAt(index));
    });
}

} // namespace ads::neuropsych
