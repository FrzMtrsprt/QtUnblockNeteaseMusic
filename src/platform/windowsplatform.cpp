#include "windowsplatform.h"

#include <QFile>
#include <QObject>
#include <QSet>
#include <QStyle>
#include <QStringList>

#include <Windows.h>
#include <strsafe.h>
#include <shlwapi.h>
#include <ShlObj.h>
#include <uxtheme.h>
#include <wininet.h>

using namespace Qt::StringLiterals;

namespace
{

    PROCESS_POWER_THROTTLING_STATE Throttle{
        PROCESS_POWER_THROTTLING_CURRENT_VERSION,
        PROCESS_POWER_THROTTLING_EXECUTION_SPEED,
        PROCESS_POWER_THROTTLING_EXECUTION_SPEED};

    PROCESS_POWER_THROTTLING_STATE Unthrottle{
        PROCESS_POWER_THROTTLING_CURRENT_VERSION,
        PROCESS_POWER_THROTTLING_EXECUTION_SPEED,
        0UL};

    QString getErrorMessage()
    {
        const DWORD dwErr = GetLastError();
        WCHAR lpMsgBuf[0x100] = {};
        FormatMessageW(
            FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL, dwErr,
            LANG_USER_DEFAULT,
            lpMsgBuf, _countof(lpMsgBuf),
            NULL);
        lpMsgBuf[_countof(lpMsgBuf) - 1] = L'\0';
        StrTrimW(lpMsgBuf, L" \t\r\n");
        WCHAR errCode[16] = {};
        StringCchPrintfW(errCode, _countof(errCode), L"0x%08lx", static_cast<unsigned long>(dwErr));
        return QObject::tr("Error %1: %2")
            .arg(QString::fromWCharArray(errCode),
                 QString::fromWCharArray(lpMsgBuf));
    }

    bool setVisualStyleToWindow(const HWND &hWnd, const bool &enable)
    {
        LPCWSTR pszSubAppName = enable ? NULL : L" ";
        LPCWSTR pszSubIdList = enable ? NULL : L" ";
        const bool ok = SUCCEEDED(SetWindowTheme(hWnd, pszSubAppName, pszSubIdList));
        if (!ok)
        {
            qWarning("%s: Unable to set visual style.", __FUNCTION__);
        }
        return ok;
    }

} // namespace

bool WindowsPlatform::setSystemProxy(const bool enable, const QString &host, const quint16 port)
{
    INTERNET_PER_CONN_OPTION_LISTW optionList;
    INTERNET_PER_CONN_OPTIONW options[3];

    optionList.dwSize = sizeof(optionList);
    optionList.pszConnection = NULL;
    optionList.dwOptionCount = 3;
    optionList.pOptions = options;

    options[0].dwOption = INTERNET_PER_CONN_FLAGS;
    options[0].Value.dwValue = enable ? PROXY_TYPE_PROXY
                                      : PROXY_TYPE_DIRECT;

    WCHAR proxy_server[MAX_PATH] = {};
    if (FAILED(StringCchPrintfW(proxy_server, _countof(proxy_server), L"%s:%u",
                                reinterpret_cast<LPCWSTR>(host.utf16()),
                                static_cast<unsigned int>(port))))
    {
        qWarning("%s: Proxy address is too long.", __FUNCTION__);
        return false;
    }
    options[1].dwOption = INTERNET_PER_CONN_PROXY_SERVER;
    options[1].Value.pszValue = proxy_server;

    WCHAR proxy_bypass[8] = L"<local>";
    options[2].dwOption = INTERNET_PER_CONN_PROXY_BYPASS;
    options[2].Value.pszValue = proxy_bypass;

    if (InternetSetOptionW(NULL, INTERNET_OPTION_PER_CONNECTION_OPTION,
                           &optionList, optionList.dwSize))
    {
        InternetSetOptionW(NULL, INTERNET_OPTION_SETTINGS_CHANGED, NULL, 0);
        InternetSetOptionW(NULL, INTERNET_OPTION_REFRESH, NULL, 0);
        return true;
    }
    qWarning("%s: Unable to set system proxy.", __FUNCTION__);
    return false;
}

bool WindowsPlatform::isSystemProxy(const QString &host, const quint16 port) const
{
    INTERNET_PER_CONN_OPTION_LISTW optionList;
    INTERNET_PER_CONN_OPTIONW options[2] = {};

    optionList.dwSize = sizeof(optionList);
    optionList.pszConnection = NULL;
    optionList.dwOptionCount = 2;
    optionList.pOptions = options;

    options[0].dwOption = INTERNET_PER_CONN_FLAGS;
    options[1].dwOption = INTERNET_PER_CONN_PROXY_SERVER;

    bool result = false;
    if (InternetQueryOptionW(NULL, INTERNET_OPTION_PER_CONNECTION_OPTION,
                             &optionList, &optionList.dwSize))
    {
        WCHAR proxy_server[MAX_PATH] = {};
        if (SUCCEEDED(StringCchPrintfW(proxy_server, _countof(proxy_server), L"%s:%u",
                                       reinterpret_cast<LPCWSTR>(host.utf16()),
                                       static_cast<unsigned int>(port))))
        {
            result = (options[0].Value.dwValue & PROXY_TYPE_PROXY) &&
                     options[1].Value.pszValue != nullptr &&
                     lstrcmpW(options[1].Value.pszValue, proxy_server) == 0;
        }
    }
    else
    {
        qWarning("%s: Unable to get system proxy.", __FUNCTION__);
    }

    // pszValue is allocated by InternetQueryOption and must be freed with GlobalFree
    GlobalFree(options[1].Value.pszValue);
    return result;
}

bool WindowsPlatform::setAutoStart(const bool enable, const bool silent)
{
    LPCWSTR lpStartupKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

    WCHAR exePath[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameW(NULL, exePath, _countof(exePath));
    if (length == 0 || length >= _countof(exePath))
    {
        qWarning("%s: Unable to get module file path.", __FUNCTION__);
        return false;
    }

    WCHAR valueName[MAX_PATH] = {};
    if (FAILED(StringCchCopyW(valueName, _countof(valueName), PathFindFileNameW(exePath))))
    {
        qWarning("%s: Unable to get module file name.", __FUNCTION__);
        return false;
    }
    PathRemoveExtensionW(valueName);

    LSTATUS status;
    if (enable)
    {
        WCHAR valueData[MAX_PATH * 2] = {};
        if (FAILED(StringCchPrintfW(valueData, _countof(valueData), L"\"%s\"%s",
                                    exePath, silent ? L" --silent" : L"")))
        {
            qWarning("%s: Startup command is too long.", __FUNCTION__);
            return false;
        }
        size_t cchData = 0;
        StringCchLengthW(valueData, _countof(valueData), &cchData);
        status = RegSetKeyValueW(
            HKEY_CURRENT_USER, lpStartupKey, valueName,
            REG_SZ, valueData,
            static_cast<DWORD>((cchData + 1) * sizeof(wchar_t)));
    }
    else
    {
        status = RegDeleteKeyValueW(HKEY_CURRENT_USER, lpStartupKey, valueName);
        if (status == ERROR_FILE_NOT_FOUND)
        {
            return true;
        }
    }

    if (status != ERROR_SUCCESS)
    {
        qWarning("%s: Unable to update startup entry (error %ld).", __FUNCTION__, static_cast<long>(status));
        return false;
    }
    return true;
}

PlatformResult WindowsPlatform::canInstallCertificate() const
{
    if (IsUserAnAdmin())
    {
        return {true, QString(), QString()};
    }
    return {false, QObject::tr("Please run QtUnblockNeteaseMusic as Administrator from context menu."), QString()};
}

PlatformResult WindowsPlatform::installCertificate(const QString &caPath)
{
    QFile caFile(caPath);
    if (!caFile.open(QIODevice::ReadOnly))
    {
        return {false, QObject::tr("Unable to read CA certificate."), caFile.errorString()};
    }
    const QByteArray caData = caFile.readAll();
    caFile.close();
    if (caData.isEmpty())
    {
        return {false, QObject::tr("Unable to read CA certificate."), QString()};
    }

    // Convert CA certificate to binary
    // Reference: https://stackoverflow.com/a/34643021
    BYTE pbCryptBuf[0x1000];
    DWORD cbCryptBuf = sizeof(pbCryptBuf);
    if (!CryptStringToBinaryA(
            caData.constData(), static_cast<DWORD>(caData.size()),
            CRYPT_STRING_BASE64_ANY,
            pbCryptBuf,
            &cbCryptBuf,
            NULL, NULL))
    {
        return {false, QObject::tr("Unable to convert CA certificate."),
                getErrorMessage()};
    }

    HCERTSTORE hStore = CertOpenStore(
        CERT_STORE_PROV_SYSTEM,
        NULL, NULL,
        CERT_SYSTEM_STORE_LOCAL_MACHINE,
        L"ROOT");
    if (!hStore)
    {
        switch (LOWORD(GetLastError()))
        {
        case ERROR_ACCESS_DENIED:
            return {false, QObject::tr("Access denied.\n"
                                       "Please run QtUnblockNeteaseMusic as "
                                       "Administrator from context menu."),
                    getErrorMessage()};
        default:
            return {false, QObject::tr("Unable to open CA certificate store."),
                    getErrorMessage()};
        }
    }

    if (!CertAddEncodedCertificateToStore(
            hStore,
            X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
            pbCryptBuf, cbCryptBuf,
            CERT_STORE_ADD_REPLACE_EXISTING,
            NULL))
    {
        CertCloseStore(hStore, 0);
        return {false, QObject::tr("Unable to add CA certificate to store."),
                getErrorMessage()};
    }

    CertCloseStore(hStore, 0);
    return {true, QObject::tr("The certificate is installed."), QString()};
}

PlatformResult WindowsPlatform::removeOldCertificates()
{
    const DWORD locations[] = {
        CERT_SYSTEM_STORE_LOCAL_MACHINE,
        CERT_SYSTEM_STORE_CURRENT_USER,
    };

    bool allOk = true;
    int numRemoved = 0;
    QStringList errorLines;

    for (const DWORD location : locations)
    {
        const QString storeName = location == CERT_SYSTEM_STORE_LOCAL_MACHINE
                                      ? u"LocalMachine\\Root"_s
                                      : u"CurrentUser\\Root"_s;
        HCERTSTORE hStore = CertOpenStore(
            CERT_STORE_PROV_SYSTEM, X509_ASN_ENCODING, NULL,
            location, L"ROOT");
        if (!hStore)
        {
            allOk = false;
            errorLines << QObject::tr("Unable to open %1: %2")
                              .arg(storeName, getErrorMessage());
            continue;
        }

        for (QByteArray sha1 : oldCaThumbprints())
        {
            CRYPT_HASH_BLOB hashBlob{
                static_cast<DWORD>(sha1.size()),
                reinterpret_cast<BYTE *>(sha1.data())};

            while (PCCERT_CONTEXT pCert = CertFindCertificateInStore(
                       hStore, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                       0, CERT_FIND_SHA1_HASH, &hashBlob, NULL))
            {
                if (CertDeleteCertificateFromStore(pCert))
                {
                    ++numRemoved;
                }
                else
                {
                    WCHAR hexThumbprint[64] = {};
                    DWORD cchHex = _countof(hexThumbprint);
                    CryptBinaryToStringW(
                        reinterpret_cast<const BYTE *>(sha1.constData()),
                        static_cast<DWORD>(sha1.size()),
                        CRYPT_STRING_HEX | CRYPT_STRING_NOCRLF,
                        hexThumbprint, &cchHex);
                    allOk = false;
                    errorLines << QObject::tr("Failed to delete %1 from %2: %3")
                                      .arg(QString::fromWCharArray(hexThumbprint),
                                           storeName, getErrorMessage());
                    // pCert has been freed even on failure; stop searching this thumbprint
                    break;
                }
            }
        }

        CertCloseStore(hStore, 0);
    }

    const QString summary = allOk
                                ? QObject::tr("Removed %1 old root certificate(s) in total.").arg(numRemoved)
                                : QObject::tr("Some old root certificates could not be removed.");
    return {allOk, summary, errorLines.join(u'\n')};
}

void WindowsPlatform::polishWindowFrame(const WId windowId, const QStyle *style)
{
    const HWND hWnd = reinterpret_cast<HWND>(windowId);
    const QByteArray szTheme = style->name().toUtf8();
    const bool bClassic = lstrcmpiA(szTheme, "Windows") == 0;

    static QSet<HWND> classicDisabledWindows;
    if (bClassic)
    {
        if (setVisualStyleToWindow(hWnd, false))
        {
            classicDisabledWindows.insert(hWnd);
        }
    }
    else if (classicDisabledWindows.remove(hWnd))
    {
        setVisualStyleToWindow(hWnd, true);
    }
}

void WindowsPlatform::setPowerThrottling(const bool enable)
{
    HANDLE hProcess = GetCurrentProcess();
    SetProcessInformation(
        hProcess,
        ProcessPowerThrottling,
        enable ? &Throttle : &Unthrottle,
        sizeof(PROCESS_POWER_THROTTLING_STATE));
    SetPriorityClass(
        hProcess,
        enable ? IDLE_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS);
}
