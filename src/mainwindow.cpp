#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "config/config.h"
#include "configdialog.h"
#include "platform/platform.h"
#include "wizardpages.h"

#include <QActionGroup>
#include <QDesktopServices>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QMessageBox>
#include <QRegularExpression>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QTimer>

using namespace Qt::StringLiterals;

MainWindow::MainWindow(Config *config)
    : QMainWindow(), ui(new Ui::MainWindow),
      config(config), statusLabel(new QLabel)
{
    ui->setupUi(this);
    ui->outText->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

    // connect MainWindow signals
    connect(ui->actionInstallCA, &QAction::triggered, this, &MainWindow::on_installCA);
    connect(ui->actionEnv, &QAction::triggered, this, &MainWindow::on_env);
    connect(ui->actionExit, &QAction::triggered, this, &MainWindow::exit);
    connect(ui->actionAbout, &QAction::triggered, this, &MainWindow::on_about);
    connect(ui->actionAboutQt, &QAction::triggered, this, &MainWindow::on_aboutQt);
    connect(ui->proxyCheckBox, &QCheckBox::clicked, this, &MainWindow::setProxy);
    connect(ui->applyBtn, &QPushButton::clicked, this, &MainWindow::on_apply);
    connect(ui->exitBtn, &QPushButton::clicked, this, &MainWindow::exit);

    // Don't allow system proxy with strict mode
    connect(ui->strictCheckBox, &QCheckBox::checkStateChanged, this, &MainWindow::on_strictChanged);

    // setup theme menu
    QActionGroup *themeGroup = new QActionGroup(this);
    themeGroup->setExclusive(true);
    for (const QString &style : QStyleFactory::keys())
    {
        // reference: https://stackoverflow.com/a/45265455
        QAction *action = ui->menuTheme->addAction(style);
        action->setCheckable(true);
        action->setData(style);
        themeGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, style]
                { setTheme(style); });
    }

    // setup color scheme menu
    QActionGroup *colorSchemeGroup = new QActionGroup(this);
    colorSchemeGroup->setExclusive(true);
    const auto addSchemeAction = [this, colorSchemeGroup](const QString &key, const QString &label)
    {
        QAction *action = ui->menuColorScheme->addAction(label);
        action->setCheckable(true);
        action->setData(key);
        colorSchemeGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, key]
                { setColorScheme(key); });
    };
    addSchemeAction(u"light"_s, tr("Light"));
    addSchemeAction(u"dark"_s, tr("Dark"));
    addSchemeAction(u"system"_s, tr("Follow System"));

    loadSettings();
    applySettings();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setTheme(const QString &theme)
{
    QStyle *style = QStyleFactory::create(theme);
    if (style)
    {
        Platform::instance().polishWindowFrame(winId(), style);
        QApplication::setStyle(style);
        QApplication::setPalette(theme == u"Windows"_s
                                     ? style->standardPalette()
                                     : QPalette());

        config->theme = theme;
        for (QAction *action : ui->menuTheme->actions())
        {
            if (action->data().isValid())
            {
                action->setChecked(action->data().toString() == theme);
            }
        }
    }
}

void MainWindow::setColorScheme(const QString &scheme)
{
    Qt::ColorScheme qtScheme = Qt::ColorScheme::Unknown;
    if (scheme == u"light"_s)
    {
        qtScheme = Qt::ColorScheme::Light;
    }
    else if (scheme == u"dark"_s)
    {
        qtScheme = Qt::ColorScheme::Dark;
    }

    QGuiApplication::styleHints()->setColorScheme(qtScheme);

    config->colorScheme = scheme;
    for (QAction *action : ui->menuColorScheme->actions())
    {
        if (action->data().isValid())
        {
            action->setChecked(action->data().toString() == scheme);
        }
    }
}

bool MainWindow::setProxy(const bool &enable)
{
    const QString host = config->params[Param::Address].value<QString>();
    const quint16 port = config->params[Param::Port].value<QString>().split(u':')[0].toUShort();
    const bool ok = Platform::instance().setSystemProxy(enable, host, port);
    if (!ok)
    {
        ui->proxyCheckBox->setChecked(isProxy());

        const QString title = tr("Error");
        const QString text =
            tr("Failed to set system proxy.\n"
               "Please check the server port "
               "and address, and try again.");

        QMessageBox *errorDlg = new QMessageBox(this);
        errorDlg->setAttribute(Qt::WA_DeleteOnClose);
        errorDlg->setWindowTitle(title);
        errorDlg->setText(text);
        errorDlg->setIcon(QMessageBox::Warning);
        errorDlg->open();
    }
    return ok;
}

bool MainWindow::isProxy()
{
    const QString host = config->params[Param::Address].value<QString>();
    const quint16 port = config->params[Param::Port].value<QString>().split(u':')[0].toUShort();
    return Platform::instance().isSystemProxy(host, port);
}

void MainWindow::gotUpdateStatus(const bool &isNewVersion, const QString &version, const QString &openUrl)
{
    if (isNewVersion)
    {
        statusLabel->setText(tr("[New version %1 is available.](%2)")
                                 .arg(version)
                                 .arg(openUrl));
        statusLabel->setTextFormat(Qt::MarkdownText);
        statusLabel->setOpenExternalLinks(true);
        ui->statusBar->addWidget(statusLabel);
        statusLabel->show();
    }
    else
    {
        ui->statusBar->removeWidget(statusLabel);
    }
}

void MainWindow::exit()
{
    qDebug("---Shutting down---");
    emit serverClose();
    updateSettings();
    QApplication::exit();
}

void MainWindow::on_serverOut(const QString &message)
{
    // Copy message so that it can still be accessed
    QTimer::singleShot(0, this, [this, message]
                       { ui->outText->appendPlainText(message); });
}

void MainWindow::on_serverErr(const QString &message)
{
    const QString title = tr("Server error");
    const QString text =
        tr("The UnblockNeteaseMusic server "
           "ran into an error.\n"
           "Please change the arguments or "
           "check port usage and try again.");

    QMessageBox *errorDlg = new QMessageBox();
    errorDlg->setAttribute(Qt::WA_DeleteOnClose);
    errorDlg->setWindowTitle(title);
    errorDlg->setText(text);
    errorDlg->setDetailedText(message);
    errorDlg->setIcon(QMessageBox::Warning);
    Platform::instance().polishWindowFrame(errorDlg->winId(), errorDlg->style());
    errorDlg->exec();
}

void MainWindow::on_installCA()
{
    const PlatformResult checkResult = Platform::instance().canInstallCertificate();
    if (!checkResult.ok)
    {
        QMessageBox::warning(this, tr("Access denied"), checkResult.message);
        return;
    }

    QWizard *wizard = new QWizard(this);
    wizard->addPage(new WizardPage1(wizard));
    wizard->addPage(new WizardPage2(wizard));
    wizard->addPage(new WizardPage3(wizard));

    wizard->setAttribute(Qt::WA_DeleteOnClose);
    wizard->setPixmap(QWizard::LogoPixmap,
                      style()->standardIcon(QStyle::SP_FileIcon).pixmap(64, 64));
    wizard->setWindowTitle(tr("Install certificate"));
    wizard->setWizardStyle(QWizard::ModernStyle);

    wizard->open();
}

void MainWindow::on_env()
{
    ConfigDialog *configDlg = new ConfigDialog(config, this);
    configDlg->setAttribute(Qt::WA_DeleteOnClose);
    configDlg->setFixedSize(configDlg->sizeHint());
    if (configDlg->exec() == QDialog::Accepted)
    {
        updateSettings();
        applySettings();
        ui->outText->clear();
        emit serverRestart();
    }
}

void MainWindow::on_about()
{
    const QPixmap logo =
        QPixmap(u":/res/icon.png"_s)
            .scaled(100, 100,
                    Qt::KeepAspectRatio,
                    Qt::SmoothTransformation);

    const QString text =
        tr("<h3>About %1</h3>"
           "<p>Version %2</p>")
            .arg(QApplication::applicationName(),
                 QApplication::applicationVersion());

    const QString info =
        tr("<p>A desktop client for UnblockNeteaseMusic, "
           "made with Qt.</p>"
           "<p>Copyright 2023 %1</p>")
            .arg(QApplication::organizationName());

    QMessageBox *aboutDlg = new QMessageBox(this);
    aboutDlg->setAttribute(Qt::WA_DeleteOnClose);
    aboutDlg->setWindowTitle(tr("About"));
    aboutDlg->setIconPixmap(logo);
    aboutDlg->setText(text);
    aboutDlg->setInformativeText(info);
    aboutDlg->setStandardButtons(QMessageBox::Ok);
    aboutDlg->setEscapeButton(QMessageBox::Ok);
    aboutDlg->addButton(QMessageBox::Help)->setText(u"GitHub"_s);

    if (aboutDlg->exec() == QMessageBox::Help)
    {
        const QUrl url(QApplication::organizationDomain());
        QDesktopServices::openUrl(url);
    }
}

void MainWindow::on_aboutQt()
{
    QMessageBox::aboutQt(this);
}

void MainWindow::on_apply()
{
    qDebug("---Restarting server---");
    const bool wasProxy = isProxy();
    updateSettings();
    ui->outText->clear();
    emit serverRestart();
    if (wasProxy)
    {
        setProxy(true);
    }
}

void MainWindow::on_strictChanged(Qt::CheckState state)
{
    ui->proxyCheckBox->setEnabled(state != Qt::Checked);
    if (isProxy() && state == Qt::Checked)
    {
        ui->proxyCheckBox->setChecked(false);
        setProxy(false);
    }
}

void MainWindow::loadSettings()
{
    qDebug("Loading settings");

    // load settings from file into variables
    config->readSettings();

    // load settings from variables into ui
    const QStringList split = config->params[Param::Port].value<QString>().split(u':');
    ui->httpEdit->setText(split[0]);
    ui->httpsEdit->setText(split.length() > 1 ? split[1] : u""_s);
    ui->addressEdit->setText(config->params[Param::Address].value<QString>());
    ui->urlEdit->setText(config->params[Param::Url].value<QString>());
    ui->hostEdit->setText(config->params[Param::Host].value<QString>());
    ui->sourceEdit->append(config->params[Param::Sources].value<QStringList>().join(u", "_s));
    ui->strictCheckBox->setChecked(config->params[Param::Strict].value<bool>());
    ui->debugCheckBox->setChecked(config->debugInfo);
    setTheme(config->theme);
    setColorScheme(config->colorScheme);

    qDebug("Load settings done");
}

void MainWindow::updateSettings()
{
    qDebug("Updating settings");

    static const QRegularExpression sep(u"\\W+"_s);

    // update settings from ui into variables
    const QString port = ui->httpsEdit->text().size()
                             ? ui->httpEdit->text() + u':' + ui->httpsEdit->text()
                             : ui->httpEdit->text();
    config->params[Param::Port].setValue(port);
    config->params[Param::Address].setValue(ui->addressEdit->text());
    config->params[Param::Url].setValue(ui->urlEdit->text());
    config->params[Param::Host].setValue(ui->hostEdit->text());
    config->params[Param::Sources].setValue(ui->sourceEdit->toPlainText().split(sep, Qt::SkipEmptyParts));
    config->params[Param::Strict].setValue(ui->strictCheckBox->isChecked());
    config->debugInfo = ui->debugCheckBox->isChecked();

    // write settings from variables into file
    config->writeSettings();

    qDebug("Update settings done");
}

void MainWindow::applySettings()
{
    Platform::instance().setAutoStart(config->startup,
                                      config->startMinimized);
}

// Event reloads
bool MainWindow::event(QEvent *e)
{
    switch (e->type())
    {
    // Hide window on escape key
    case QEvent::KeyPress:
    {
        if (static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape)
        {
            hide();
        }
        break;
    }

    // Set window border on show
    case QEvent::Show:
    {
        Platform::instance().polishWindowFrame(winId(), style());
        Platform::instance().setPowerThrottling(false);
        break;
    }

    // Enable power throttling whenever hidden (Esc, tray toggle, or close)
    case QEvent::Hide:
    {
        Platform::instance().setPowerThrottling(true);
        break;
    }

    // Close all child dialogs on close
    case QEvent::Close:
    {
        for (QDialog *dialog : findChildren<QDialog *>())
        {
            dialog->close();
        }
        break;
    }

    // Update proxy checkbox on window activation
    case QEvent::WindowActivate:
    {
        ui->proxyCheckBox->setChecked(isProxy());
        break;
    }

    // Set window border for child dialogs, skipping popups/menus/tooltips
    case QEvent::ChildAdded:
    {
        QObject *object = static_cast<QChildEvent *>(e)->child();
        if (object && object->isWidgetType())
        {
            QWidget *widget = static_cast<QWidget *>(object);
            if (widget->isWindow() &&
                (widget->windowType() == Qt::Window || widget->windowType() == Qt::Dialog))
            {
                Platform::instance().polishWindowFrame(widget->winId(), widget->style());
            }
        }
        break;
    }

    default:
        break;
    };
    return QMainWindow::event(e);
}
