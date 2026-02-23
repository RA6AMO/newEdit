#include "Dialogs_for_row_add/ChoiceAdd.h"
#include "Dialogs_for_row_add/DialogUiUtils.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QListWidget>

const QHash<QString, QStringList> ChoiceAddDialog::kFieldOptions = {
    { QStringLiteral("cutting_materials"),
      {
          QStringLiteral("Сталь углеродистая"),
          QStringLiteral("Сталь легированная"),
          QStringLiteral("Нержавеющая сталь"),
          QStringLiteral("Чугун"),
          QStringLiteral("Алюминий и сплавы"),
          QStringLiteral("Латунь"),
          QStringLiteral("Бронза"),
          QStringLiteral("Титановые сплавы"),
          QStringLiteral("Жаропрочные сплавы"),
          QStringLiteral("Пластики (инженерные)")
      } }
    ,
    { QStringLiteral("status"),
        {
            QStringLiteral("черновик"),
            QStringLiteral("на согласовании"),
            QStringLiteral("утвержден"),
            QStringLiteral("архив"),
        } }

};

ChoiceAddDialog::ChoiceAddDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUi(this);

    connect(BackBTN, &QPushButton::clicked, this, &ChoiceAddDialog::onBackClicked);
    connect(CancelBTN, &QPushButton::clicked, this, &ChoiceAddDialog::onCancelClicked);
    connect(NextBTN, &QPushButton::clicked, this, &ChoiceAddDialog::onNextClicked);
    connect(AddOptionBTN, &QPushButton::clicked, this, &ChoiceAddDialog::onAddOptionClicked);
    connect(RemoveOptionBTN, &QPushButton::clicked, this, &ChoiceAddDialog::onRemoveOptionClicked);
    selectedListWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    selectedListWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(selectedListWidget, &QListWidget::itemSelectionChanged, this, &ChoiceAddDialog::updateRemoveButtonState);
}

QStringList ChoiceAddDialog::optionsForField(const QString& fieldDbName) const
{
    return kFieldOptions.value(fieldDbName.trimmed().toLower());
}

void ChoiceAddDialog::setupOptions(const QString& fieldDbName, const EditResult& initial)
{
    m_fieldDbName = fieldDbName;
    m_selectedOptions.clear();

    const QStringList allOptions = optionsForField(fieldDbName);
    const auto initialValue = initial.effectiveValue();
    const QString initialText =
        (initialValue && initialValue->isValid()) ? initialValue->toString().trimmed() : QString();
    if (!initialText.isEmpty()) {
        const QStringList parts = initialText.split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (const QString& part : parts) {
            const QString trimmed = part.trimmed();
            if (trimmed.isEmpty()) {
                continue;
            }
            if (allOptions.contains(trimmed) && !m_selectedOptions.contains(trimmed)) {
                m_selectedOptions.append(trimmed);
            }
        }
    }

    refillAvailableOptions();
}

void ChoiceAddDialog::refillAvailableOptions()
{
    updateSelectedListWidget();
    const QStringList allOptions = optionsForField(m_fieldDbName);
    QStringList available;
    for (const QString& opt : allOptions) {
        if (!m_selectedOptions.contains(opt)) {
            available.append(opt);
        }
    }
    comboBox->clear();
    comboBox->addItems(available);
    if (comboBox->count() > 0) {
        comboBox->setCurrentIndex(0);
    }
    AddOptionBTN->setVisible(!available.isEmpty());
    RemoveOptionBTN->setVisible(!m_selectedOptions.isEmpty());
    updateRemoveButtonState();
}

void ChoiceAddDialog::updateSelectedListWidget()
{
    selectedListWidget->clear();
    selectedListWidget->addItems(m_selectedOptions);
}

void ChoiceAddDialog::updateRemoveButtonState()
{
    RemoveOptionBTN->setEnabled(selectedListWidget->currentRow() >= 0);
}

QString ChoiceAddDialog::selectedValuesString() const
{
    return m_selectedOptions.join(QStringLiteral(", "));
}

QString ChoiceAddDialog::resultValueString() const
{
    return m_selectedOptions.isEmpty() ? comboBox->currentText().trimmed() : selectedValuesString();
}

void ChoiceAddDialog::onAddOptionClicked()
{
    const QString current = comboBox->currentText().trimmed();
    if (current.isEmpty() || m_selectedOptions.contains(current)) {
        return;
    }
    m_selectedOptions.append(current);
    refillAvailableOptions();
}

void ChoiceAddDialog::onRemoveOptionClicked()
{
    const int row = selectedListWidget->currentRow();
    if (row < 0 || row >= m_selectedOptions.size()) {
        return;
    }
    m_selectedOptions.removeAt(row);
    refillAvailableOptions();
}

void ChoiceAddDialog::onBackClicked()
{
    done(ResultPrev);
}

void ChoiceAddDialog::onCancelClicked()
{
    reject();
}

void ChoiceAddDialog::onNextClicked()
{
    done(ResultNext);
}

EditResult ChoiceAddDialog::edit(QWidget* parent,
                                 const QString& fieldDbName,
                                 const QString& fieldTitle,
                                 const EditResult& initial,
                                 bool canGoBack,
                                 bool isLast)
{
    ChoiceAddDialog dlg(parent);
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);
    dlg.setupOptions(fieldDbName, initial);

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
            dlg.AddOptionBTN->setEnabled(false);
            dlg.AddOptionBTN->setVisible(false);
            dlg.RemoveOptionBTN->setEnabled(false);
            dlg.RemoveOptionBTN->setVisible(false);
        } else {
            dlg.comboBox->setEnabled(true);
            if (hasCache && cachedIndex >= 0 && cachedIndex < dlg.comboBox->count()) {
                dlg.comboBox->setCurrentIndex(cachedIndex);
            } else if (dlg.comboBox->count() > 0 && dlg.comboBox->currentIndex() < 0) {
                dlg.comboBox->setCurrentIndex(0);
            }
            dlg.AddOptionBTN->setEnabled(true);
            dlg.refillAvailableOptions();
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

void ChoiceAddDialog::setupOptionsFromList(const QString& fieldDbName, const QStringList& initial)
{
    m_fieldDbName = fieldDbName;
    m_selectedOptions.clear();

    const QStringList allOptions = optionsForField(fieldDbName);
    for (const QString& item : initial) {
        const QString trimmed = item.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }
        if (allOptions.contains(trimmed) && !m_selectedOptions.contains(trimmed)) {
            m_selectedOptions.append(trimmed);
        }
    }

    refillAvailableOptions();
}

QStringList ChoiceAddDialog::selectForFilter(QWidget *parent,
                                             const QString &fieldDbName,
                                             const QString &fieldTitle,
                                             const QStringList &initial)
{
    ChoiceAddDialog dlg(parent);
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);
    dlg.setupOptionsFromList(fieldDbName, initial);

    // Скрываем элементы, не нужные для фильтра
    dlg.checkBox_Nullble->setVisible(false);
    dlg.BackBTN->setVisible(false);
    dlg.CancelBTN->setVisible(true);

    // «Применить» вместо «Добавить»
    DialogUiUtils::configureNavButtons(dlg.BackBTN, dlg.NextBTN,
                                       /*canGoBack=*/false,
                                       /*isLast=*/true,
                                       QStringLiteral("Применить"),
                                       QStringLiteral("Применить"));

    const int result = dlg.exec();
    if (result == ResultNext) {
        return dlg.m_selectedOptions;
    }
    return initial; // отмена — возвращаем исходный набор
}
