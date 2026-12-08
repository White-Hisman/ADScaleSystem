#include "mmse_model.h"

MmseModel::MmseModel(QObject *parent)
    : QObject(parent),
      m_orientation(0),
      m_memory(0),
      m_attention(0),
      m_language(0)
{
}

int MmseModel::calcScore() const
{
    return m_orientation + m_memory + m_attention + m_language;
}
