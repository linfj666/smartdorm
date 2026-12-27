#ifndef DATABASE_H
#define DATABASE_H

#include <QSqlDatabase>
#include <QString>
#include "models.h"

class Database
{
public:
    static Database &instance();

    bool initialize();
    QString path() const { return m_path; }
    QSqlDatabase mainDb() const;
    QSqlDatabase openConnection(const QString &connectionName);

    bool authenticate(const QString &username, const QString &password, UserInfo &user) const;
    static QString hashPassword(const QString &password, const QString &salt);
    void logEvent(const QString &username, const QString &action,
                  const QString &detail = QString()) const;

private:
    Database() = default;
    bool ensureSchema();
    bool seed();

    QString m_path;
};

#endif // DATABASE_H
