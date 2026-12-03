#include "placeholdermodule.h"
#include "app/placeholderpage.h"

namespace ads {

PlaceholderModule::PlaceholderModule(QString id,
                                     QString title,
                                     ModuleCategory category,
                                     QString owner,
                                     QString plannedPhase,
                                     QString description)
    : m_id(std::move(id))
    , m_title(std::move(title))
    , m_category(category)
    , m_owner(std::move(owner))
    , m_plannedPhase(std::move(plannedPhase))
    , m_description(std::move(description))
{
}

QWidget *PlaceholderModule::createWidget(ModuleContext *context, QWidget *parent)
{
    Q_UNUSED(context);
    return new PlaceholderPage(this, parent);
}

} // namespace ads
