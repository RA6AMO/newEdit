#include "Dialogs_for_row_add/ChoiceAdd.h"
#include "Dialogs_for_row_add/DialogUiUtils.h"

#include <QCheckBox>

const QHash<QString, QStringList> ChoiceAddDialog::kFieldOptions = {
    { QStringLiteral("cutting_material"),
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
};

ChoiceAddDialog::ChoiceAddDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUi(this);

    connect(BackBTN, &QPushButton::clicked, this, &ChoiceAddDialog::onBackClicked);
    connect(CancelBTN, &QPushButton::clicked, this, &ChoiceAddDialog::onCancelClicked);
    connect(NextBTN, &QPushButton::clicked, this, &ChoiceAddDialog::onNextClicked);
}

QStringList ChoiceAddDialog::optionsForField(const QString& fieldDbName) const
{
    return kFieldOptions.value(fieldDbName.trimmed().toLower());
}

void ChoiceAddDialog::setupOptions(const QString& fieldDbName, const EditResult& initial)
{
    comboBox->clear();

    QStringList options = optionsForField(fieldDbName);
    if (!options.isEmpty()) {
        comboBox->addItems(options);
    }

    const QString initialText =
        (initial.value && initial.value->isValid()) ? initial.value->toString().trimmed() : QString();
    if (!initialText.isEmpty()) {
        if (comboBox->findText(initialText) < 0) {
            comboBox->addItem(initialText);
        }
        comboBox->setCurrentText(initialText);
    } else if (comboBox->count() > 0) {
        comboBox->setCurrentIndex(0);
    }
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
            const QString selectedText = dlg.comboBox->currentText().trimmed();
            editResult.value = QVariant::fromValue(selectedText);
        }
    } else {
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}
