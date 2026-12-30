#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QLibraryInfo>
#include <QMessageBox>
#include <QObject>
#include <QThread>
#include <QTimer>
#include <QTranslator>
#include <SingleApplication>

#ifdef Q_OS_WIN
#include <Windows.h>
#endif

#include "config/config.h"
#include "mainwindow.h"
#include "server.h"
#include "tray.h"
#include "updatechecker.h"
#include "version.h"

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    SingleApplication a(argc, argv, true);
    a.setApplicationName(PROJECT_NAME);
    a.setApplicationVersion(PROJECT_VERSION);
    a.setOrganizationName(PROJECT_AUTHOR);
    a.setOrganizationDomain(PROJECT_HOMEPAGE_URL);

    QCommandLineParser parser;
    parser.setSingleDashWordOptionMode(QCommandLineParser::ParseAsLongOptions);
    const QCommandLineOption silentOption(u"silent"_s);
    parser.addOption(silentOption);
    parser.process(a);

    QDir::setCurrent(QApplication::applicationDirPath());

    const QLocale locale = QLocale();
    const QString translationsPath =
        QLibraryInfo::path(QLibraryInfo::TranslationsPath);

    // load app translations
    QTranslator appTranslator;
    // look up e.g. :/i18n/QtUnblockNeteaseMusic_en.qm
    if (appTranslator.load(locale, u"QtUnblockNeteaseMusic"_s, u"_"_s, u":/i18n"_s))
    {
        a.installTranslator(&appTranslator);
    }

    // load Qt base translations (qtbase_zh_CN.qm is embedded in qrc)
    QTranslator baseTranslator;
    // look up e.g. :/i18n/qtbase_zh_CN.qm or {current_path}/translations/qt_en.qm
    if (baseTranslator.load(locale, u"qtbase"_s, u"_"_s, u":/i18n"_s) ||
        baseTranslator.load(locale, u"qt"_s, u"_"_s, translationsPath) ||
        baseTranslator.load(locale, u"qt"_s, u"_"_s, u"translations"_s))
    {
        a.installTranslator(&baseTranslator);
    }

    if (a.isSecondary())
    {
#ifdef Q_OS_WIN
        AllowSetForegroundWindow((DWORD)a.primaryPid());
#endif
        if (a.sendMessage(" "_ba))
        {
            return 0;
        }
        QMessageBox::warning(nullptr, QApplication::applicationName(),
                             QObject::tr("Another instance is already running."));
        return 1;
    }

    Config config;

    MainWindow w(&config);

    Tray tray(&w);

    Server server(&config);
    QObject::connect(&server, &Server::out, &w, &MainWindow::on_serverOut);
    QObject::connect(&server, &Server::err, &w, &MainWindow::on_serverErr);
    QObject::connect(&w, &MainWindow::serverClose, &server, &Server::close);
    QObject::connect(&w, &MainWindow::serverRestart, &server, &Server::restart);

    // Start server in another thread
    QThread serverThread;
    server.moveToThread(&serverThread);
    QObject::connect(&serverThread, &QThread::started, &server, &Server::start);
    QObject::connect(&a, &QApplication::aboutToQuit, [&serverThread]
                     { serverThread.quit(); 
                       serverThread.wait(); });
    serverThread.start();

    UpdateChecker updateChecker;
    QObject::connect(&updateChecker, &UpdateChecker::ready, &w, &MainWindow::gotUpdateStatus);
    QTimer::singleShot(1000, &updateChecker, &UpdateChecker::checkUpdate);

    // Open when second instance started
    QObject::connect(&a, &SingleApplication::receivedMessage, &w, [&w]
                     {
#ifdef Q_OS_WIN
                         ShowWindow((HWND)w.winId(), SW_RESTORE);
#endif
                         w.show();
                         w.activateWindow(); });

    // Disable proxy before quit or shutdown
    QObject::connect(&a, &QApplication::aboutToQuit, &w, [&w]
                     { if (w.isProxy()) w.setProxy(false); });

    // Don't quit when closing dialog
    a.setQuitOnLastWindowClosed(false);

    tray.setVisible(true);

    // don't show window if "--silent" in arguments
    if (!parser.isSet(silentOption) && !config.startMinimized)
    {
        w.show();
    }

    return a.exec();
}
