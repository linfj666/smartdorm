#include "tablemodel.h"

#include <QColor>

SimpleTableModel::SimpleTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int SimpleTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int SimpleTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_headers.size();
}

QVariant SimpleTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return QVariant();
    const QStringList &row = m_rows.at(index.row());
    if (index.column() < 0 || index.column() >= row.size())
        return QVariant();

    if (role == Qt::DisplayRole)
        return row.at(index.column());
    if (role == Qt::ToolTipRole && index.column() == m_leftAlignColumn)
        return row.at(index.column());
    if (role == Qt::TextAlignmentRole)
        return int((index.column() == m_leftAlignColumn ? Qt::AlignLeft : Qt::AlignHCenter)
                   | Qt::AlignVCenter);
    if (role == Qt::ForegroundRole)
        return QColor(QStringLiteral("#0f172a"));
    return QVariant();
}

QVariant SimpleTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return QVariant();
    if (orientation == Qt::Horizontal) {
        if (section >= 0 && section < m_headers.size())
            return m_headers.at(section);
        return QVariant();
    }
    return section + 1;
}

void SimpleTableModel::setRows(const QStringList &headers, const QVector<QStringList> &rows,
                               int leftAlignColumn)
{
    beginResetModel();
    m_headers = headers;
    m_rows = rows;
    m_leftAlignColumn = leftAlignColumn;
    endResetModel();
}

void SimpleTableModel::clearRows()
{
    beginResetModel();
    m_rows.clear();
    endResetModel();
}

QString SimpleTableModel::cellText(int row, int column) const
{
    if (row < 0 || row >= m_rows.size())
        return QString();
    const QStringList &values = m_rows.at(row);
    if (column < 0 || column >= values.size())
        return QString();
    return values.at(column);
}
