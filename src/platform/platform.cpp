#include "platform.h"

#include <QObject>

#if defined(Q_OS_WIN)
#include "windowsplatform.h"
#endif

Platform &Platform::instance()
{
#if defined(Q_OS_WIN)
    static WindowsPlatform backend;
#else
    static Platform backend;
#endif
    return backend;
}

bool Platform::setSystemProxy(const bool, const QString &, const quint16)
{
    return false;
}

bool Platform::isSystemProxy(const QString &, const quint16) const
{
    return false;
}

bool Platform::setAutoStart(const bool, const bool)
{
    return false;
}

PlatformResult Platform::canInstallCertificate() const
{
    return {false, QObject::tr("Not supported on this platform yet."), QString()};
}

PlatformResult Platform::installCertificate(const QString &)
{
    return {false, QObject::tr("Not supported on this platform yet."), QString()};
}

PlatformResult Platform::removeOldCertificates()
{
    return {false, QObject::tr("Not supported on this platform yet."), QString()};
}

void Platform::polishWindowFrame(WId, const QStyle *)
{
}

void Platform::setPowerThrottling(bool)
{
}

const QByteArrayList &Platform::oldCaThumbprints()
{
    static const QByteArrayList thumbprints = {
        QByteArray::fromHex("34682E5295AD64D4EE5AB90CB0BD83EFC4C79B95"), // 2019-03 UnblockNeteaseMusic Proxy CA
        QByteArray::fromHex("B10703A5F07392F389B0878F71399AD14B13BC99"), // 2019-05 O=GitHub.com @nondanee
        QByteArray::fromHex("0DFCC87E93413D08FD10D1612B52B06FDA3199AE"), // 2021-04 O=1715173329
        QByteArray::fromHex("7D3EA9D87EA2F2600FCCE237AA8989B8805549DC"), // 2022-04 O=nobody
    };
    return thumbprints;
}
