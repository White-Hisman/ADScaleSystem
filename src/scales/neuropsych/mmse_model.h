#ifndef MMSE_MODEL_H
#define MMSE_MODEL_H

#include <QObject>

class MmseModel : public QObject
{
    Q_OBJECT
public:
    explicit MmseModel(QObject *parent = nullptr);

    int calcScore() const;

private:
    int m_orientation;
    int m_memory;
    int m_attention;
    int m_language;
};

#endif
