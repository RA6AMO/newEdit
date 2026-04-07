#pragma once

#include <QAbstractTableModel>
#include <QVariantMap>
#include <QVector>
#include <QString>

struct RemoteLookupColumnSpec
{
    QString key;
    QString title;
    int width = -1;
    Qt::Alignment alignment = Qt::AlignLeft | Qt::AlignVCenter;
};

class RemoteLookupTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit RemoteLookupTableModel(QObject *parent = nullptr);

    void setColumns(QVector<RemoteLookupColumnSpec> columns);
    void setRows(QVector<QVariantMap> rows);
    void clear();

    QVector<RemoteLookupColumnSpec> columns() const;
    QVariantMap rowMap(int row) const;
    QVariant valueAt(int row, const QString &key) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

private:
    QVector<RemoteLookupColumnSpec> m_columns;
    QVector<QVariantMap> m_rows;
};
