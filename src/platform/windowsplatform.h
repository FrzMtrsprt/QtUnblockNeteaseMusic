#pragma once

#include "platform.h"

class WindowsPlatform : public Platform
{
public:
    bool setSystemProxy(bool enable, const QString &host, quint16 port) override;
    bool isSystemProxy(const QString &host, quint16 port) const override;

    bool setAutoStart(bool enable, bool silent) override;

    PlatformResult canInstallCertificate() const override;
    PlatformResult installCertificate(const QString &caPath) override;
    PlatformResult removeOldCertificates() override;

    void polishWindowFrame(WId windowId, const QStyle *style) override;
    void setPowerThrottling(bool enable) override;
};
