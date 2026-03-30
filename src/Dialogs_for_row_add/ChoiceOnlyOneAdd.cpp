#include "Dialogs_for_row_add/ChoiceOnlyOneAdd.h"
#include "Dialogs_for_row_add/DialogUiUtils.h"

#include <QCheckBox>
#include <QComboBox>

namespace {

QString canonicalOrRawValue(const QString &fieldDbName,
                            const QString &value,
                            const int nodeId,
                            const QString &tableName)
{
    const QString canonical = canonicalChoiceValueForField(fieldDbName, value, nodeId, tableName);
    return canonical.trimmed().isEmpty() ? value.trimmed() : canonical;
}

void populateChoiceCombo(QComboBox *comboBox,
                         const QString &fieldDbName,
                         const QVector<ChoiceOptionEntry> &options,
                         QString &selectedCanonicalValue,
                         const QString &initialValue,
                         const int nodeId,
                         const QString &tableName)
{
    comboBox->clear();
    selectedCanonicalValue.clear();

    const QString normalizedInitial = initialValue.trimmed();
    const QString initialCanonical = canonicalOrRawValue(fieldDbName, normalizedInitial, nodeId, tableName);
    bool currentInserted = false;

    for (const ChoiceOptionEntry &option : options) {
        if (!option.showInSelector) {
            continue;
        }
        comboBox->addItem(option.titleRu, option.canonicalValue);
        if (!initialCanonical.isEmpty() && option.canonicalValue == initialCanonical) {
            comboBox->setCurrentIndex(comboBox->count() - 1);
            selectedCanonicalValue = option.canonicalValue;
            currentInserted = true;
        }
    }

    if (!initialCanonical.isEmpty() && !currentInserted) {
        comboBox->insertItem(0,
                             displayLabelForChoiceFieldValue(fieldDbName, normalizedInitial, nodeId, tableName),
                             initialCanonical);
        comboBox->setCurrentIndex(0);
        selectedCanonicalValue = initialCanonical;
        currentInserted = true;
    }

    if (!currentInserted && comboBox->count() > 0) {
        comboBox->setCurrentIndex(0);
        selectedCanonicalValue = comboBox->currentData().toString();
    }
}

} // namespace

ChoiceOnlyOneAddDialog::ChoiceOnlyOneAddDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUi(this);

    connect(BackBTN, &QPushButton::clicked, this, &ChoiceOnlyOneAddDialog::onBackClicked);
    connect(CancelBTN, &QPushButton::clicked, this, &ChoiceOnlyOneAddDialog::onCancelClicked);
    connect(NextBTN, &QPushButton::clicked, this, &ChoiceOnlyOneAddDialog::onNextClicked);
}

bool ChoiceOnlyOneAddDialog::hasOptionsForField(const QString &fieldDbName,
                                                const int currentNodeId,
                                                const QString &tableName)
{
    return hasSingleChoiceOptionsForField(fieldDbName, currentNodeId, tableName);
}

QString ChoiceOnlyOneAddDialog::displayLabelForFieldValue(const QString &fieldDbName,
                                                          const QString &value,
                                                          const int currentNodeId,
                                                          const QString &tableName)
{
    return displayLabelForChoiceFieldValue(fieldDbName, value, currentNodeId, tableName);
}

QVector<ChoiceOptionEntry> ChoiceOnlyOneAddDialog::optionsForField(const QString& fieldDbName,
                                                                   const int nodeId,
                                                                   const QString &tableName) const
{
    return singleChoiceOptionsForField(fieldDbName, nodeId, tableName);
}

void ChoiceOnlyOneAddDialog::setupOptions(const QString& fieldDbName,
                                          const EditResult& initial,
                                          const int nodeId,
                                          const QString &tableName)
{
    m_fieldDbName = fieldDbName;

    const auto initialValue = initial.effectiveValue();
    const QString initialText =
        (initialValue && initialValue->isValid()) ? initialValue->toString().trimmed() : QString();

    populateChoiceCombo(comboBox,
                        fieldDbName,
                        optionsForField(fieldDbName, nodeId, tableName),
                        m_selectedCanonicalValue,
                        initialText,
                        nodeId,
                        tableName);
}

void ChoiceOnlyOneAddDialog::setupOptionsForFilter(const QString& fieldDbName,
                                                   const QString& initial,
                                                   const int nodeId,
                                                   const QString &tableName)
{
    m_fieldDbName = fieldDbName;

    populateChoiceCombo(comboBox,
                        fieldDbName,
                        optionsForField(fieldDbName, nodeId, tableName),
                        m_selectedCanonicalValue,
                        initial.trimmed(),
                        nodeId,
                        tableName);
}

QString ChoiceOnlyOneAddDialog::resultValueString() const
{
    const QString currentCanonical = comboBox->currentData().toString().trimmed();
    return currentCanonical.isEmpty() ? m_selectedCanonicalValue : currentCanonical;
}

void ChoiceOnlyOneAddDialog::onBackClicked()
{
    done(ResultPrev);
}

void ChoiceOnlyOneAddDialog::onCancelClicked()
{
    reject();
}

void ChoiceOnlyOneAddDialog::onNextClicked()
{
    done(ResultNext);
}

EditResult ChoiceOnlyOneAddDialog::edit(QWidget* parent,
                                        const QString& fieldDbName,
                                        const QString& fieldTitle,
                                        const EditResult& initial,
                                        const int currentNodeId,
                                        const QString &tableName,
                                        bool canGoBack,
                                        bool isLast)
{
    ChoiceOnlyOneAddDialog dlg(parent);
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);
    dlg.setupOptions(fieldDbName, initial, currentNodeId, tableName);

    dlg.checkBox_Nullble->setVisible(initial.itsNullable);
    dlg.checkBox_Nullble->setChecked(initial.itsNullable ? initial.itsNull : false);

    int cachedIndex = -1;
    bool hasCache = false;
    auto applyNullState = [&]() {
        const bool isNull = dlg.checkBox_Nullble->isChecked();
        if (isNull) {
            if (!hasCache) {
                cachedIndex = dlg.comboBox->currentIndex();
                hasCache = true;
            }
            dlg.comboBox->setCurrentIndex(-1);
            dlg.comboBox->setEnabled(false);
        } else {
            dlg.comboBox->setEnabled(true);
            if (hasCache && cachedIndex >= 0 && cachedIndex < dlg.comboBox->count()) {
                dlg.comboBox->setCurrentIndex(cachedIndex);
            } else if (dlg.comboBox->count() > 0 && dlg.comboBox->currentIndex() < 0) {
                dlg.comboBox->setCurrentIndex(0);
            }
        }
    };
    QObject::connect(dlg.checkBox_Nullble, &QCheckBox::toggled, &dlg, [&]() { applyNullState(); });
    applyNullState();

    DialogUiUtils::configureNavButtons(dlg.BackBTN, dlg.NextBTN, canGoBack, isLast);

    const int result = dlg.exec();

    EditResult editResult;
    editResult.itsNullable = initial.itsNullable;
    editResult.itsNull = initial.itsNullable && dlg.checkBox_Nullble->isChecked();

    if (result == ResultPrev) {
        editResult.nav = EditNav::Prev;
    } else if (result == ResultNext) {
        editResult.nav = EditNav::Next;
        if (!editResult.itsNull) {
            editResult.setScalarPayload(QVariant::fromValue(dlg.resultValueString()));
        }
    } else {
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}

QString ChoiceOnlyOneAddDialog::selectForFilter(QWidget* parent,
                                                const QString& fieldDbName,
                                                const QString& fieldTitle,
                                                const QString& initial,
                                                const int currentNodeId,
                                                const QString &tableName)
{
    ChoiceOnlyOneAddDialog dlg(parent);
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);
    dlg.setupOptionsForFilter(fieldDbName, initial, currentNodeId, tableName);

    dlg.checkBox_Nullble->setVisible(false);
    dlg.BackBTN->setVisible(false);
    dlg.CancelBTN->setVisible(true);

    DialogUiUtils::configureNavButtons(dlg.BackBTN, dlg.NextBTN,
                                       /*canGoBack=*/false,
                                       /*isLast=*/true,
                                       QStringLiteral("Применить"),
                                       QStringLiteral("Применить"));

    const int result = dlg.exec();
    if (result == ResultNext) {
        return dlg.resultValueString();
    }
    return initial;
}
