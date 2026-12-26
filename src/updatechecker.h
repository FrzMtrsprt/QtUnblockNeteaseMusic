#pragma once

#include <QObject>

class QSimpleUpdater;

class UpdateChecker : public QObject
{
    Q_OBJECT
public:
    UpdateChecker();
    ~UpdateChecker();
    void checkUpdate();
signals:
    void ready(const bool &isNewVersion, const QString &version, const QString &url);

private:
    QSimpleUpdater *m_updater;
};
