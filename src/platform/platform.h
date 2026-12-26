#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QtGui/qwindowdefs.h>

class QStyle;

struct PlatformResult
{
    bool ok;
    QString message;
    QString detail;
};

class Platform
{
public:
    virtual ~Platform() = default;

    static Platform &instance();

    virtual bool setSystemProxy(bool enable, const QString &host, quint16 port);
    virtual bool isSystemProxy(const QString &host, quint16 port) const;

    virtual bool setAutoStart(bool enable, bool silent);

    virtual PlatformResult canInstallCertificate() const;
    virtual PlatformResult installCertificate(const QString &caPath);
    virtual PlatformResult removeOldCertificates();

    virtual void polishWindowFrame(WId windowId, const QStyle *style);
    virtual void setPowerThrottling(bool enable);

protected:
    static const QList<QByteArray> &oldCaThumbprints();
};
