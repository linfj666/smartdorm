#ifndef TABLEMODEL_H
#define TABLEMODEL_H

#include <QAbstractTableModel>
#include <QStringList>
#include <QVector>

/**
 * 简单的只读表格模型，用于 QTableView。
 * 支持表头、二维字符串数据和可选左对齐列。
 */
class SimpleTableModel : public QAbstractTableModel
{
public:
    explicit SimpleTableModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;

    void setRows(const QStringList &headers, const QVector<QStringList> &rows,
                 int leftAlignColumn = -1);
    void clearRows();
    QString cellText(int row, int column) const;

private:
    QStringList m_headers;
    QVector<QStringList> m_rows;
    int m_leftAlignColumn = -1;
};

#endif // TABLEMODEL_H
