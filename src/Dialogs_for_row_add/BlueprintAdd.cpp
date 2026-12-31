#include "Dialogs_for_row_add/BlueprintAdd.h"

#include "Dialogs_for_row_add/DialogUiUtils.h"

#include <QCheckBox>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

namespace {
static constexpr qint64 MAX_BLUEPRINT_FILE_BYTES = 1024LL * 1024LL * 1024LL; // 1 GB
}

BlueprintAddDialog::BlueprintAddDialog(QWidget *parent)
    : QDialog(parent)
{
    setupUi(this);
    setupUiState();
    populateStatuses();

    connect(BackBTN, &QPushButton::clicked, this, &BlueprintAddDialog::onBackClicked);
    connect(CancelBTN, &QPushButton::clicked, this, &BlueprintAddDialog::onCancelClicked);
    connect(NextBTN, &QPushButton::clicked, this, &BlueprintAddDialog::onNextClicked);
    connect(pushButtonBrowse, &QPushButton::clicked, this, &BlueprintAddDialog::onBrowseClicked);
    connect(pushButtonLook, &QPushButton::clicked, this, &BlueprintAddDialog::onLookClicked);
    connect(checkBoxBegin, &QCheckBox::toggled, this, &BlueprintAddDialog::onBeginToggled);
    connect(checkBoxEnd, &QCheckBox::toggled, this, &BlueprintAddDialog::onEndToggled);
}

void BlueprintAddDialog::setupUiState()
{
    lineEditPath->setReadOnly(true);

    dateTimeEditBegin->setDisplayFormat(QStringLiteral("dd.MM.yyyy HH:mm"));
    dateTimeEditEnd->setDisplayFormat(QStringLiteral("dd.MM.yyyy HH:mm"));
    dateTimeEditBegin->setCalendarPopup(true);
    dateTimeEditEnd->setCalendarPopup(true);
    dateTimeEditBegin->setDateTime(QDateTime::currentDateTime());
    dateTimeEditEnd->setDateTime(QDateTime::currentDateTime());

    checkBoxBegin->setChecked(false);
    checkBoxEnd->setChecked(false);
    dateTimeEditBegin->setEnabled(false);
    dateTimeEditEnd->setEnabled(false);

    pushButtonLook->setEnabled(false);
}

void BlueprintAddDialog::populateStatuses()
{
    comboBoxStatus->clear();
    comboBoxStatus->addItem(QStringLiteral("черновик"));
    comboBoxStatus->addItem(QStringLiteral("на согласовании"));
    comboBoxStatus->addItem(QStringLiteral("утвержден"));
    comboBoxStatus->addItem(QStringLiteral("архив"));
    comboBoxStatus->setCurrentIndex(0);
}

void BlueprintAddDialog::applyInitial(const EditResult &initial)
{
    QVariantMap draft;
    if (initial.payload && initial.payload->kind == EditPayload::Kind::BlueprintDraft) {
        draft = initial.payload->meta;
    } else if (initial.value && initial.value->isValid() && initial.value->canConvert<QVariantMap>()) {
        draft = initial.value->toMap();
    }

    if (draft.isEmpty()) {
        return;
    }

    lineEditNameOf->setText(draft.value(QStringLiteral("name")).toString());
    lineEditRevision->setText(draft.value(QStringLiteral("revision")).toString());
    lineEditVersion->setText(draft.value(QStringLiteral("version")).toString());
    textEdit->setPlainText(draft.value(QStringLiteral("comment")).toString());
    lineEditPath->setText(draft.value(QStringLiteral("filePath")).toString());

    const QString status = draft.value(QStringLiteral("status")).toString();
    if (!status.isEmpty()) {
        const int idx = comboBoxStatus->findText(status);
        if (idx >= 0) {
            comboBoxStatus->setCurrentIndex(idx);
        }
    }

    const bool hasBegin = draft.value(QStringLiteral("hasBegin")).toBool();
    const bool hasEnd = draft.value(QStringLiteral("hasEnd")).toBool();
    checkBoxBegin->setChecked(hasBegin);
    checkBoxEnd->setChecked(hasEnd);

    const QDateTime begin = QDateTime::fromString(draft.value(QStringLiteral("beginAt")).toString(), Qt::ISODate);
    const QDateTime end = QDateTime::fromString(draft.value(QStringLiteral("endAt")).toString(), Qt::ISODate);
    if (begin.isValid()) {
        dateTimeEditBegin->setDateTime(begin);
        m_cachedBegin = begin;
        m_hasCachedBegin = true;
    }
    if (end.isValid()) {
        dateTimeEditEnd->setDateTime(end);
        m_cachedEnd = end;
        m_hasCachedEnd = true;
    }

    onBeginToggled(hasBegin);
    onEndToggled(hasEnd);
    updateLookAvailability();
}

void BlueprintAddDialog::updateLookAvailability()
{
    pushButtonLook->setEnabled(isPathAllowedAndExisting(lineEditPath->text()));
}

bool BlueprintAddDialog::hasForbiddenSqlSequence(const QString &text) const
{
    static const QList<QRegularExpression> patterns = {
        QRegularExpression(QStringLiteral("'")),
        QRegularExpression(QStringLiteral("\"")),
        QRegularExpression(QStringLiteral(";")),
        QRegularExpression(QStringLiteral("--")),
        QRegularExpression(QStringLiteral("/\\*")),
        QRegularExpression(QStringLiteral("\\*/"))
    };

    for (const QRegularExpression &re : patterns) {
        if (text.contains(re)) {
            return true;
        }
    }
    return false;
}

bool BlueprintAddDialog::isPathAllowedAndExisting(const QString &path) const
{
    const QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile() || !fi.isAbsolute()) {
        return false;
    }

    const QString ext = fi.suffix().toLower();
    static const QSet<QString> allowed = {
        QStringLiteral("cdw"),
        QStringLiteral("pdf"),
        QStringLiteral("dwg"),
        QStringLiteral("dxf"),
        QStringLiteral("step"),
        QStringLiteral("stp"),
        QStringLiteral("igs"),
        QStringLiteral("iges")
    };
    return allowed.contains(ext);
}

bool BlueprintAddDialog::isFileSizeAllowed(const QString &path) const
{
    const QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile()) {
        return false;
    }
    return fi.size() <= MAX_BLUEPRINT_FILE_BYTES;
}

bool BlueprintAddDialog::validateAndShowError() const
{
    if (comboBoxStatus->currentText().trimmed().isEmpty()) {
        QMessageBox::warning(const_cast<BlueprintAddDialog *>(this),
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Выберите статус."),
                             QMessageBox::Ok);
        return false;
    }

    const QString comment = textEdit->toPlainText();
    if (hasForbiddenSqlSequence(comment)) {
        QMessageBox::warning(const_cast<BlueprintAddDialog *>(this),
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Комментарии содержат недопустимые символы или последовательности."),
                             QMessageBox::Ok);
        return false;
    }

    const QString path = lineEditPath->text().trimmed();
    if (!isPathAllowedAndExisting(path)) {
        QMessageBox::warning(const_cast<BlueprintAddDialog *>(this),
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Выберите локальный файл чертежа допустимого типа."),
                             QMessageBox::Ok);
        return false;
    }
    if (!isFileSizeAllowed(path)) {
        QMessageBox::warning(const_cast<BlueprintAddDialog *>(this),
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Размер файла превышает 1 ГБ."),
                             QMessageBox::Ok);
        return false;
    }

    if (checkBoxBegin->isChecked() && checkBoxEnd->isChecked()
        && dateTimeEditEnd->dateTime() < dateTimeEditBegin->dateTime()) {
        QMessageBox::warning(const_cast<BlueprintAddDialog *>(this),
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Дата конца эксплуатации не может быть меньше даты начала."),
                             QMessageBox::Ok);
        return false;
    }

    return true;
}

QVariantMap BlueprintAddDialog::buildDraft() const
{
    QVariantMap draft;
    draft.insert(QStringLiteral("name"), lineEditNameOf->text().trimmed());
    draft.insert(QStringLiteral("revision"), lineEditRevision->text().trimmed());
    draft.insert(QStringLiteral("version"), lineEditVersion->text().trimmed());
    draft.insert(QStringLiteral("comment"), textEdit->toPlainText().trimmed());
    draft.insert(QStringLiteral("status"), comboBoxStatus->currentText().trimmed());
    draft.insert(QStringLiteral("filePath"), lineEditPath->text().trimmed());

    const bool hasBegin = checkBoxBegin->isChecked();
    const bool hasEnd = checkBoxEnd->isChecked();
    draft.insert(QStringLiteral("hasBegin"), hasBegin);
    draft.insert(QStringLiteral("hasEnd"), hasEnd);

    if (hasBegin) {
        draft.insert(QStringLiteral("beginAt"), dateTimeEditBegin->dateTime().toString(Qt::ISODate));
    }
    if (hasEnd) {
        draft.insert(QStringLiteral("endAt"), dateTimeEditEnd->dateTime().toString(Qt::ISODate));
    }
    return draft;
}

void BlueprintAddDialog::onBackClicked()
{
    done(ResultPrev);
}

void BlueprintAddDialog::onCancelClicked()
{
    reject();
}

void BlueprintAddDialog::onNextClicked()
{
    if (!validateAndShowError()) {
        return;
    }
    done(ResultNext);
}

void BlueprintAddDialog::onBrowseClicked()
{
    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("Выберите файл чертежа"),
        QString(),
        QStringLiteral("Чертежи (*.cdw *.pdf *.dwg *.dxf *.step *.stp *.igs *.iges)")
    );
    if (path.isEmpty()) {
        return;
    }

    if (!isPathAllowedAndExisting(path)) {
        QMessageBox::warning(this,
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Выбран недопустимый файл."),
                             QMessageBox::Ok);
        return;
    }
    if (!isFileSizeAllowed(path)) {
        QMessageBox::warning(this,
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Размер файла превышает 1 ГБ."),
                             QMessageBox::Ok);
        return;
    }

    lineEditPath->setText(path);
    updateLookAvailability();
}

void BlueprintAddDialog::onLookClicked()
{
    const QString path = lineEditPath->text().trimmed();
    if (!isPathAllowedAndExisting(path)) {
        QMessageBox::warning(this,
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Файл недоступен для открытия."),
                             QMessageBox::Ok);
        updateLookAvailability();
        return;
    }

    const bool ok = QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    if (!ok) {
        QMessageBox::warning(this,
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Не удалось открыть файл приложением по умолчанию."),
                             QMessageBox::Ok);
    }
}

void BlueprintAddDialog::onBeginToggled(bool checked)
{
    if (!checked) {
        m_cachedBegin = dateTimeEditBegin->dateTime();
        m_hasCachedBegin = true;
        dateTimeEditBegin->setEnabled(false);
        return;
    }

    dateTimeEditBegin->setEnabled(true);
    if (m_hasCachedBegin && m_cachedBegin.isValid()) {
        dateTimeEditBegin->setDateTime(m_cachedBegin);
    }
}

void BlueprintAddDialog::onEndToggled(bool checked)
{
    if (!checked) {
        m_cachedEnd = dateTimeEditEnd->dateTime();
        m_hasCachedEnd = true;
        dateTimeEditEnd->setEnabled(false);
        return;
    }

    dateTimeEditEnd->setEnabled(true);
    if (m_hasCachedEnd && m_cachedEnd.isValid()) {
        dateTimeEditEnd->setDateTime(m_cachedEnd);
    }
}

EditResult BlueprintAddDialog::edit(QWidget *parent,
                                    const QString &fieldTitle,
                                    const EditResult &initial,
                                    bool canGoBack,
                                    bool isLast)
{
    BlueprintAddDialog dlg(parent);
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);
    DialogUiUtils::configureNavButtons(dlg.BackBTN, dlg.NextBTN, canGoBack, isLast);
    dlg.applyInitial(initial);

    const int result = dlg.exec();

    EditResult out;
    out.itsNullable = initial.itsNullable;
    out.itsNull = false;

    if (result == ResultPrev) {
        out.nav = EditNav::Prev;
    } else if (result == ResultNext) {
        out.nav = EditNav::Next;
        out.setBlueprintPayload(dlg.buildDraft());
    } else {
        out.nav = EditNav::Cancel;
    }

    return out;
}

EditResult BlueprintAddDialog::editForUpdate(QWidget *parent, const QString &fieldTitle)
{
    BlueprintAddDialog dlg(parent);
    dlg.comboBoxStatus->insertItem(0, tr("Оставить текущий статус"));
    dlg.comboBoxStatus->setCurrentIndex(0);
    dlg.lineEditRevision->setPlaceholderText(tr("Оставить текущую ревизию"));
    dlg.lineEditNameOf->setPlaceholderText(tr("Оставить текущее название"));
    dlg.textEdit->setPlaceholderText(tr("Оставить текущий комментарий"));
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);
    DialogUiUtils::configureNavButtons(dlg.BackBTN, dlg.NextBTN, false, true,
                                        QStringLiteral("Обновить"), QStringLiteral("Обновить"));

    const int result = dlg.exec();

    EditResult out;
    out.itsNullable = false;
    out.itsNull = false;

    if (result == ResultNext) {
        out.nav = EditNav::Next;
        auto draft = dlg.buildDraft();
        draft.insert("editMetadata", true);
        if (dlg.comboBoxStatus->currentIndex() == 0) draft.remove("status");
        for (const auto key : {"name", "revision", "comment"})
            if (draft.value(key).toString().isEmpty()) draft.remove(key);
        out.setBlueprintPayload(draft);
    } else {
        out.nav = EditNav::Cancel;
    }

    return out;
}
