#include "wizardpages.h"

#ifdef Q_OS_WIN
#include "utils/winutils.h"
#endif

#include <QBoxLayout>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCommandLinkButton>
#include <QFileDialog>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>

using namespace Qt::StringLiterals;

WizardPage1::WizardPage1(QWidget *parent)
    : QWizardPage(parent)
{
    QCommandLinkButton *unmCommand = new QCommandLinkButton(this);
    unmCommand->setCheckable(true);
    unmCommand->setText(tr("UnblockNeteaseMusic CA certificate"));
    unmCommand->setDescription(tr("Install the certificate from UnblockNeteaseMusic."));
    QCommandLinkButton *otherCommand = new QCommandLinkButton(this);
    otherCommand->setCheckable(true);
    otherCommand->setText(tr("Other certificate"));
    otherCommand->setDescription(tr("Install the certificate from file."));

    QButtonGroup *buttonGroup = new QButtonGroup(this);
    buttonGroup->addButton(unmCommand);
    buttonGroup->addButton(otherCommand);
    buttonGroup->setId(unmCommand, 0);
    buttonGroup->setId(otherCommand, 1);

    QVBoxLayout *vboxLayout = new QVBoxLayout(this);
    vboxLayout->addWidget(unmCommand);
    vboxLayout->addWidget(otherCommand);

    QCheckBox *removeOldCaCheck = new QCheckBox(this);
    removeOldCaCheck->setText(tr("Also remove old root certificates"));
    removeOldCaCheck->setToolTip(tr("After installing the new certificate, remove historical UnblockNeteaseMusic root certificates from LocalMachine and CurrentUser root stores."));
    removeOldCaCheck->setChecked(false);
    vboxLayout->addWidget(removeOldCaCheck);
    registerField(u"removeOldCA"_s, removeOldCaCheck);

    setLayout(vboxLayout);
    setTitle(tr("Select certificate"));
    setSubTitle(tr("Please select the certificate to install."));

    connect(buttonGroup, &QButtonGroup::buttonClicked,
            this, &WizardPage1::on_clicked);
}

WizardPage1::~WizardPage1()
{
}

int WizardPage1::nextId() const
{
    return findChild<QButtonGroup *>()->checkedId() == 0 ? 2 : 1;
}

bool WizardPage1::isComplete() const
{
    return findChild<QButtonGroup *>()->checkedId() != -1;
}

bool WizardPage1::validatePage()
{
    switch (findChild<QButtonGroup *>()->checkedId())
    {
    case 0:
        setField(u"fileName"_s, u":/certs/ca.crt"_s);
        break;
    case 1:
        setField(u"fileName"_s, QString());
        break;
    default:
        break;
    }
    return true;
}

void WizardPage1::on_clicked()
{
    if (findChild<QButtonGroup *>()->checkedId() == 0)
    {
        setButtonText(QWizard::NextButton, tr("&Install"));
    }
    else
    {
        setButtonText(QWizard::NextButton, wizard()->buttonText(QWizard::NextButton));
    }
    completeChanged();
}

WizardPage2::WizardPage2(QWidget *parent)
    : QWizardPage(parent)
{
    QLineEdit *lineEdit = new QLineEdit(this);
    lineEdit->setReadOnly(true);
    QPushButton *browseButton = new QPushButton(this);
    browseButton->setText(tr("Browse..."));

    QHBoxLayout *hboxLayout = new QHBoxLayout(this);
    hboxLayout->addWidget(lineEdit);
    hboxLayout->addWidget(browseButton);

    setLayout(hboxLayout);
    setTitle(tr("Select file"));
    setSubTitle(tr("Please select the certificate file to install."));
    setButtonText(QWizard::NextButton, tr("&Install"));

    connect(browseButton, &QPushButton::clicked,
            this, &WizardPage2::on_browse);
    connect(lineEdit, &QLineEdit::textChanged,
            this, &QWizardPage::completeChanged);

    registerField(u"fileName"_s, lineEdit);
}

WizardPage2::~WizardPage2()
{
}

int WizardPage2::nextId() const
{
    return 2;
}

bool WizardPage2::isComplete() const
{
    return !findChild<QLineEdit *>()->text().isEmpty();
}

void WizardPage2::on_browse()
{
    QFileDialog dialog(this);
    dialog.setFileMode(QFileDialog::ExistingFile);
    dialog.setNameFilter(tr("Certificate files (*.crt)"));
    if (dialog.exec() == QDialog::Accepted)
    {
        findChild<QLineEdit *>()->setText(dialog.selectedFiles()[0]);
    }
}

WizardPage3::WizardPage3(QWidget *parent)
    : QWizardPage(parent)
{
    QLabel *errorLabel = new QLabel(this);
    errorLabel->setObjectName(u"errorLabel"_s);

    QLabel *detailsEdit = new QLabel(this);
    detailsEdit->setObjectName(u"detailsEdit"_s);
    detailsEdit->setAlignment(Qt::AlignTop);
    detailsEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    detailsEdit->setTextInteractionFlags(Qt::TextSelectableByMouse);

    QVBoxLayout *detailsLayout = new QVBoxLayout(this);
    detailsLayout->addWidget(detailsEdit);

    QGroupBox *detailsBox = new QGroupBox(this);
    detailsBox->setTitle(tr("Details"));
    detailsBox->setLayout(detailsLayout);

    QVBoxLayout *vboxLayout = new QVBoxLayout(this);
    vboxLayout->addWidget(errorLabel);
    vboxLayout->addWidget(detailsBox);

    setLayout(vboxLayout);
}

WizardPage3::~WizardPage3()
{
}

void WizardPage3::initializePage()
{
    qDebug() << "Installing certificate " + field(u"fileName"_s).toString();
#ifdef Q_OS_WIN
    auto [succeed, message, detail] = WinUtils::installCA(field(u"fileName"_s).toString());
#else
    auto [succeed, message, detail] = std::make_tuple(false, u"Unsupported"_s, QString());
#endif
    setTitle(succeed ? tr("Install succeeded") : tr("Install failed"));
    setSubTitle(succeed ? tr("The certificate has been added to the root certificate store.")
                        : tr("The certificate could not be added to the root certificate store."));

#ifdef Q_OS_WIN
    if (succeed && field(u"removeOldCA"_s).toBool())
    {
        const auto [removeOk, removeMessage, removeDetail] = WinUtils::removeOldCAs();
        if (!removeOk)
        {
            setSubTitle(tr("The new certificate was installed, but some old certificates could not be removed."));
        }
        message.append(u"\n"_s).append(removeMessage);
        if (!removeDetail.isEmpty())
            if (!detail.isEmpty())
                detail.append(u"\n\n"_s).append(removeDetail);
            else
                detail = removeDetail;
    }
#endif

    findChild<QLabel *>(u"errorLabel"_s)->setText(message);
    findChild<QLabel *>(u"detailsEdit"_s)->setText(detail);
}
