#include "TableInteract/TableInteractNewRowCreationWizardController.h"

#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "Lan/RowFillerConnector.h"
#include "Table/MainTable.h"
#include "Table/TableDataModel.h"

#include <QDateTime>
#include <QImage>

TableInteractNewRowCreationWizardController::TableInteractNewRowCreationWizardController(
    MainTable *tableView,
    TableDataModel *tableModel,
    RowFillerConnector *rowFillerConnector,
    std::shared_mutex *currentTableMutex,
    std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
    QObject *parent
)
    : QObject(parent)
    , m_tableView(tableView)
    , m_tableModel(tableModel)
    , m_rowFillerConnector(rowFillerConnector)
    , m_currentTableMutex(currentTableMutex)
    , m_currentTableData(currentTableData)
{
}

void TableInteractNewRowCreationWizardController::handleRowAddRequested()
{
    if (!m_tableModel) {
        return;
    }

    createNewRowforCurrentTable();
}

void TableInteractNewRowCreationWizardController::createNewRowforCurrentTable()
{
    if (!m_tableModel || !m_currentTableMutex || !m_currentTableData) {
        return;
    }

    QString tableName;
    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        tableName = m_currentTableData->first;
        columns = m_currentTableData->second;
    }

    NewRowDraft row;
    row.table = tableName;

    for (const ColumnDescriptor &c : columns) {

        if (c.dbName == QStringLiteral("global_id")) {
            row.fields.insert(c.dbName, QVariant()); // для INSERT отправляем NULL
            row.Types.insert(c.dbName, c.type);
            continue;
        }

        auto put = [&](QVariant v) {
            row.fields.insert(c.dbName, c.defaultValue.isValid() ? c.defaultValue : v);
            row.Types.insert(c.dbName, c.type);
        };

        switch (c.type) {
        case TableColumnType::Integer:        put(QVariant::fromValue<qint64>(0)); break;
        case TableColumnType::Double:         put(0.0); break;
        case TableColumnType::Boolean:        put(false); break;
        case TableColumnType::String:         put(QString()); break;
        case TableColumnType::Date:           put(QDateTime::currentDateTime()); break;
        case TableColumnType::Image:          put(QByteArray()); break;         // метаданные/имя файла (опционально)
        case TableColumnType::ImageWithLink:  put(QByteArray()); break;
        case TableColumnType::File:           put(QString()); break;
        case TableColumnType::FileWithLink:   put(QString()); break;
        case TableColumnType::Folder:         put(QString()); break;
        case TableColumnType::Link:           put(QString()); break;
        case TableColumnType::ButtonDelegate: put(QString("ButtonDelegate")); break;
        case TableColumnType::CustomDelegate: put(QString("CustomDelegate")); break;
        default:                              put(QVariant()); break;
        }
    }

    // Собираем только те колонки, которые реально редактируются.
    // Это делает Prev/Next предсказуемыми и корректно вычисляет "последний шаг" (isLast).
    QVector<int> editableColumnIdx;
    editableColumnIdx.reserve(columns.size());
    for (int i = 0; i < columns.size(); ++i) {
        const auto &c = columns[i];
        if (c.dbName == QStringLiteral("id") || c.dbName == QStringLiteral("global_id")
            || c.dbName == QStringLiteral("child_type_id")
            || c.dbName == QStringLiteral("is_deleted") || c.dbName == QStringLiteral("deleted_at")) {
            continue;
        }
        if (c.type == TableColumnType::ButtonDelegate) continue;
        if (c.type == TableColumnType::CustomDelegate) continue;
        editableColumnIdx.push_back(i);
    }

    auto buildInitial = [&](const ColumnDescriptor &col) {
        EditResult initial;
        const QVariant initialValue = row.fields.value(col.dbName);
        if (initialValue.isValid()) {
            initial.value = initialValue;
        }
        initial.Name = row.NameOpt.value(col.dbName);
        initial.Link = row.LinkOpt.value(col.dbName);
        initial.itsNullable = col.isNullable;
        initial.itsNull = col.isNullable && (!initialValue.isValid() || initialValue.isNull());
        return initial;
    };

    auto commitEdit = [&](const ColumnDescriptor &col, const EditResult &tempResult) -> bool {
        const bool isImageCol = (col.type == TableColumnType::Image || col.type == TableColumnType::ImageWithLink);

        // NULL (для nullable-полей): отправляем QVariant() => JSON null на сервер.
        if (col.isNullable && tempResult.itsNull) {
            row.fields[col.dbName] = QVariant(); // ключ оставляем, чтобы draft.fields не стал пустым
            row.additionalFields.remove(col.dbName);
            if (col.type == TableColumnType::ImageWithLink) {
                row.NameOpt.remove(col.dbName);
                row.LinkOpt.remove(col.dbName);
            }
            return true;
        }

        // Для изображений разрешаем “пустое значение” (это значит: не добавлять/очистить изображение).
        if (isImageCol && (!tempResult.value || !tempResult.value->isValid() || tempResult.value->isNull())) {
            row.fields[col.dbName] = QVariant(); // ключ оставляем, чтобы draft.fields не стал пустым
            row.additionalFields.remove(col.dbName);
            if (col.type == TableColumnType::ImageWithLink) {
                row.NameOpt.remove(col.dbName);
                row.LinkOpt.remove(col.dbName);
            }
            return true;
        }

        if (!tempResult.value || !tempResult.value->isValid()) {
            qWarning() << "Невалидное значение для" << col.dbName;
            return false;
        }

        // Доп. защита: если пришёл QImage(), считаем это “пустым изображением”.
        if (isImageCol && tempResult.value->canConvert<QImage>()) {
            const QImage img = qvariant_cast<QImage>(*tempResult.value);
            if (img.isNull()) {
                row.fields[col.dbName] = QVariant();
                row.additionalFields.remove(col.dbName);
                if (col.type == TableColumnType::ImageWithLink) {
                    row.NameOpt.remove(col.dbName);
                    row.LinkOpt.remove(col.dbName);
                }
                return true;
            }
        }

        row.fields[col.dbName] = *tempResult.value;

        if (col.type == TableColumnType::Image || col.type == TableColumnType::ImageWithLink) {
            // additionalValue опционален: не разыменовываем, если его нет
            if (tempResult.additionalValue && tempResult.additionalValue->isValid()) {
                row.additionalFields[col.dbName] = *tempResult.additionalValue;
            }
        }

        if (col.type == TableColumnType::ImageWithLink) {
            row.NameOpt[col.dbName] = tempResult.Name;
            row.LinkOpt[col.dbName] = tempResult.Link;
        }
        return true;
    };

    int step = 0;
    while (0 <= step && step < editableColumnIdx.size()) {
        const int colIdx = editableColumnIdx[step];
        const auto &col = columns[colIdx];

        const bool canGoBack = (step > 0);
        const bool isLast = (step == editableColumnIdx.size() - 1);

        const EditResult initial = buildInitial(col);
        const EditResult tempResult = ValueDialogFactory::edit(
            m_tableView,
            col.type,
            col.dbName,
            col.title,
            initial,
            canGoBack,
            isLast
        );

        switch (tempResult.nav) {
        case EditNav::Cancel:
            return; // отменить создание строки целиком

        case EditNav::Prev:
            step--;
            break;

        case EditNav::Next:
            if (commitEdit(col, tempResult)) {
                step++;
            }
            break;
        }
    }

    if (m_rowFillerConnector) {
        m_rowFillerConnector->sendNewRow(row);
    }
}
