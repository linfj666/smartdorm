#include "database.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QVariant>

Database &Database::instance()
{
    static Database db;
    return db;
}

bool Database::initialize()
{
    if (QSqlDatabase::contains(QStringLiteral("main")))
        return true;

    m_path = QCoreApplication::applicationDirPath() + QStringLiteral("/smartdorm.db");
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("main"));
    db.setDatabaseName(m_path);
    db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
    if (!db.open()) {
        qWarning() << "open database failed:" << db.lastError().text();
        return false;
    }

    QSqlQuery pragma(db);
    pragma.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    pragma.exec(QStringLiteral("PRAGMA synchronous=NORMAL"));
    pragma.exec(QStringLiteral("PRAGMA foreign_keys=OFF"));

    if (!ensureSchema())
        return false;
    if (!seed())
        return false;
    return true;
}

QSqlDatabase Database::mainDb() const
{
    return QSqlDatabase::database(QStringLiteral("main"));
}

QSqlDatabase Database::openConnection(const QString &connectionName)
{
    if (QSqlDatabase::contains(connectionName))
        return QSqlDatabase::database(connectionName);

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
    db.setDatabaseName(m_path);
    db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
    if (!db.open()) {
        qWarning() << "open worker database failed:" << db.lastError().text();
        return db;
    }
    QSqlQuery q(db);
    q.exec(QStringLiteral("PRAGMA busy_timeout=5000"));
    q.exec(QStringLiteral("PRAGMA synchronous=NORMAL"));
    q.exec(QStringLiteral("PRAGMA foreign_keys=OFF"));
    return db;
}

bool Database::ensureSchema()
{
    const QStringList statements = {
        QStringLiteral("CREATE TABLE IF NOT EXISTS User("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "username TEXT UNIQUE NOT NULL,"
                       "password_hash TEXT NOT NULL,"
                       "salt TEXT NOT NULL,"
                       "full_name TEXT,"
                       "role TEXT NOT NULL,"
                       "enabled INTEGER NOT NULL DEFAULT 1,"
                       "room_id INTEGER)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS Building("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "name TEXT UNIQUE NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS Room("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "building_id INTEGER NOT NULL,"
                       "floor INTEGER NOT NULL,"
                       "room_no TEXT NOT NULL,"
                       "status INTEGER NOT NULL DEFAULT 1,"
                       "FOREIGN KEY(building_id) REFERENCES Building(id))"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS Device("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "room_id INTEGER NOT NULL,"
                       "device_no TEXT UNIQUE NOT NULL,"
                       "type TEXT,"
                       "rated_power REAL DEFAULT 1200,"
                       "enabled INTEGER DEFAULT 1,"
                       "FOREIGN KEY(room_id) REFERENCES Room(id))"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS Reading("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "device_id INTEGER NOT NULL,"
                       "ts INTEGER NOT NULL,"
                       "voltage REAL,"
                       "current REAL,"
                       "power REAL,"
                       "energy REAL,"
                       "temperature REAL,"
                       "smoke INTEGER,"
                       "leakage INTEGER,"
                       "quality TEXT,"
                       "FOREIGN KEY(device_id) REFERENCES Device(id))"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_reading_dev_ts ON Reading(device_id, ts)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_reading_ts ON Reading(ts)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS AlarmRule("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "name TEXT,"
                       "metric TEXT,"
                       "comparator TEXT,"
                       "threshold REAL,"
                       "duration_sec INTEGER DEFAULT 0,"
                       "level TEXT,"
                       "enabled INTEGER NOT NULL DEFAULT 1)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS Alarm("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "device_id INTEGER,"
                       "room_id INTEGER,"
                       "rule_id INTEGER,"
                       "level TEXT,"
                       "message TEXT,"
                       "value REAL,"
                       "start_ts INTEGER,"
                       "end_ts INTEGER,"
                       "status TEXT,"
                       "ack_user TEXT,"
                       "ack_ts INTEGER,"
                       "ack_note TEXT,"
                       "source TEXT NOT NULL DEFAULT '系统报警')"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_alarm_status ON Alarm(status, start_ts)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_alarm_dev ON Alarm(device_id, rule_id, status)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS Payment("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "user_id INTEGER,"
                       "room_id INTEGER NOT NULL,"
                       "amount REAL NOT NULL,"
                       "method TEXT,"
                       "ts INTEGER NOT NULL,"
                       "note TEXT)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_payment_room_ts ON Payment(room_id, ts)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS EventLog("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "username TEXT,"
                       "action TEXT,"
                       "detail TEXT,"
                       "ts INTEGER)")
    };

    QSqlQuery q(mainDb());
    for (const QString &sql : statements) {
        if (!q.exec(sql)) {
            qWarning() << "schema failed:" << q.lastError().text() << sql;
            return false;
        }
    }

    // 从早期 P0 数据库平滑升级：User 表增加 room_id 列
    bool hasRoomId = false;
    QSqlQuery info(mainDb());
    if (info.exec(QStringLiteral("PRAGMA table_info(User)"))) {
        while (info.next()) {
            if (info.value(1).toString() == QLatin1String("room_id")) {
                hasRoomId = true;
                break;
            }
        }
    }
    if (!hasRoomId) {
        if (!q.exec(QStringLiteral("ALTER TABLE User ADD COLUMN room_id INTEGER"))) {
            qWarning() << "add User.room_id failed:" << q.lastError().text();
            return false;
        }
    }

    // 区分系统自动报警和学生主动上报
    bool hasAlarmSource = false;
    QSqlQuery alarmInfo(mainDb());
    if (alarmInfo.exec(QStringLiteral("PRAGMA table_info(Alarm)"))) {
        while (alarmInfo.next()) {
            if (alarmInfo.value(1).toString() == QLatin1String("source")) {
                hasAlarmSource = true;
                break;
            }
        }
    }
    if (!hasAlarmSource) {
        if (!q.exec(QStringLiteral(
                "ALTER TABLE Alarm ADD COLUMN source TEXT NOT NULL DEFAULT '系统报警'"))) {
            qWarning() << "add Alarm.source failed:" << q.lastError().text();
            return false;
        }
    }
    return true;
}

bool Database::seed()
{
    QSqlDatabase dbObj = mainDb();
    QSqlQuery q(dbObj);

    // 用户
    q.exec(QStringLiteral("SELECT COUNT(*) FROM User"));
    if (q.next() && q.value(0).toInt() == 0) {
        struct SeedUser { const char *username; const char *password; const char *fullName; const char *role; const char *salt; };
        const SeedUser users[] = {
            {"admin", "123456", "系统管理员", "admin", "sd_admin_salt_2026"},
            {"manager", "123456", "宿管员", "manager", "sd_manager_salt_2026"}
        };
        QSqlQuery ins(dbObj);
        ins.prepare(QStringLiteral("INSERT INTO User(username,password_hash,salt,full_name,role,enabled) VALUES(?,?,?,?,?,1)"));
        for (const SeedUser &u : users) {
            ins.addBindValue(QString::fromUtf8(u.username));
            ins.addBindValue(hashPassword(QString::fromUtf8(u.password), QString::fromUtf8(u.salt)));
            ins.addBindValue(QString::fromUtf8(u.salt));
            ins.addBindValue(QString::fromUtf8(u.fullName));
            ins.addBindValue(QString::fromUtf8(u.role));
            if (!ins.exec())
                qWarning() << "seed user failed:" << ins.lastError().text();
        }
    }

    // 楼栋、房间、设备
    q.exec(QStringLiteral("SELECT COUNT(*) FROM Building"));
    if (q.next() && q.value(0).toInt() == 0) {
        const QStringList buildings = {QStringLiteral("1号楼"), QStringLiteral("2号楼"), QStringLiteral("3号楼")};
        for (int b = 0; b < buildings.size(); ++b) {
            QSqlQuery insB(dbObj);
            insB.prepare(QStringLiteral("INSERT INTO Building(name) VALUES(?)"));
            insB.addBindValue(buildings.at(b));
            if (!insB.exec()) {
                qWarning() << "seed building failed:" << insB.lastError().text();
                continue;
            }
            const int buildingId = insB.lastInsertId().toInt();
            for (int floor = 1; floor <= 2; ++floor) {
                for (int n = 1; n <= 5; ++n) {
                    const QString roomNo = QStringLiteral("%1%2").arg(floor).arg(n, 2, 10, QLatin1Char('0'));
                    QSqlQuery insR(dbObj);
                    insR.prepare(QStringLiteral("INSERT INTO Room(building_id,floor,room_no,status) VALUES(?,?,?,1)"));
                    insR.addBindValue(buildingId);
                    insR.addBindValue(floor);
                    insR.addBindValue(roomNo);
                    if (!insR.exec()) {
                        qWarning() << "seed room failed:" << insR.lastError().text();
                        continue;
                    }
                    const int roomId = insR.lastInsertId().toInt();
                    QSqlQuery insD(dbObj);
                    insD.prepare(QStringLiteral("INSERT INTO Device(room_id,device_no,type,rated_power,enabled) VALUES(?,?,?,?,1)"));
                    insD.addBindValue(roomId);
                    insD.addBindValue(QStringLiteral("D%1-%2").arg(b + 1).arg(roomNo));
                    insD.addBindValue(QStringLiteral("智能电表"));
                    insD.addBindValue(1200.0);
                    if (!insD.exec())
                        qWarning() << "seed device failed:" << insD.lastError().text();
                }
            }
        }
    }

    // 报警规则
    q.exec(QStringLiteral("SELECT COUNT(*) FROM AlarmRule"));
    if (q.next() && q.value(0).toInt() == 0) {
        struct SeedRule { const char *name; const char *metric; const char *cmp; double threshold; int duration; const char *level; };
        const SeedRule rules[] = {
            {"过压报警", "voltage", ">", 250.0, 5, "警告"},
            {"欠压报警", "voltage", "<", 190.0, 5, "提示"},
            {"过流报警", "current", ">", 16.0, 3, "警告"},
            {"过功率报警", "power", ">", 3000.0, 5, "严重"},
            {"超温报警", "temperature", ">", 60.0, 3, "严重"},
            {"烟雾报警", "smoke", "==", 1.0, 0, "紧急"},
            {"漏电报警", "leakage", "==", 1.0, 0, "紧急"},
            {"设备离线", "offline", ">", 15.0, 0, "警告"}
        };
        QSqlQuery ins(dbObj);
        ins.prepare(QStringLiteral("INSERT INTO AlarmRule(name,metric,comparator,threshold,duration_sec,level,enabled) VALUES(?,?,?,?,?,?,1)"));
        for (const SeedRule &r : rules) {
            ins.addBindValue(QString::fromUtf8(r.name));
            ins.addBindValue(QString::fromUtf8(r.metric));
            ins.addBindValue(QString::fromUtf8(r.cmp));
            ins.addBindValue(r.threshold);
            ins.addBindValue(r.duration);
            ins.addBindValue(QString::fromUtf8(r.level));
            if (!ins.exec())
                qWarning() << "seed rule failed:" << ins.lastError().text();
        }
    }

    // 学生演示账号：一个学生绑定一间房
    struct SeedStudent {
        const char *username;
        const char *password;
        const char *fullName;
        const char *salt;
        const char *building;
        const char *roomNo;
    };
    const SeedStudent students[] = {
        {"student1", "123456", "张同学", "sd_student1_salt_2026", "1号楼", "101"},
        {"student2", "123456", "李同学", "sd_student2_salt_2026", "1号楼", "102"}
    };
    for (const SeedStudent &student : students) {
        const QString username = QString::fromUtf8(student.username);
        QSqlQuery exists(dbObj);
        exists.prepare(QStringLiteral("SELECT id FROM User WHERE username=?"));
        exists.addBindValue(username);
        if (exists.exec() && exists.next())
            continue;

        QSqlQuery roomQ(dbObj);
        roomQ.prepare(QStringLiteral(
            "SELECT r.id FROM Room r JOIN Building b ON b.id=r.building_id "
            "WHERE b.name=? AND r.room_no=? LIMIT 1"));
        roomQ.addBindValue(QString::fromUtf8(student.building));
        roomQ.addBindValue(QString::fromUtf8(student.roomNo));
        if (!roomQ.exec() || !roomQ.next()) {
            qWarning() << "seed student room not found:" << username;
            continue;
        }
        const int roomId = roomQ.value(0).toInt();

        QSqlQuery insS(dbObj);
        insS.prepare(QStringLiteral(
            "INSERT INTO User(username,password_hash,salt,full_name,role,enabled,room_id) "
            "VALUES(?,?,?,?,?,1,?)"));
        insS.addBindValue(username);
        insS.addBindValue(hashPassword(QString::fromUtf8(student.password),
                                       QString::fromUtf8(student.salt)));
        insS.addBindValue(QString::fromUtf8(student.salt));
        insS.addBindValue(QString::fromUtf8(student.fullName));
        insS.addBindValue(QStringLiteral("student"));
        insS.addBindValue(roomId);
        if (!insS.exec())
            qWarning() << "seed student failed:" << insS.lastError().text();
    }
    return true;
}

QString Database::hashPassword(const QString &password, const QString &salt)
{
    const QByteArray data = (salt + password).toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

bool Database::authenticate(const QString &username, const QString &password, UserInfo &user) const
{
    QSqlQuery q(mainDb());
    q.prepare(QStringLiteral("SELECT id,username,password_hash,salt,full_name,role,enabled,room_id FROM User WHERE username=?"));
    q.addBindValue(username.trimmed());
    if (!q.exec() || !q.next())
        return false;
    if (q.value(6).toInt() == 0)
        return false;
    const QString storedHash = q.value(2).toString();
    const QString salt = q.value(3).toString();
    if (storedHash != hashPassword(password, salt))
        return false;

    user.id = q.value(0).toInt();
    user.username = q.value(1).toString();
    user.fullName = q.value(4).toString();
    user.role = q.value(5).toString();
    user.roomId = q.value(7).toInt();
    return true;
}

void Database::logEvent(const QString &username, const QString &action, const QString &detail) const
{
    QSqlQuery q(mainDb());
    q.prepare(QStringLiteral("INSERT INTO EventLog(username,action,detail,ts) VALUES(?,?,?,?)"));
    q.addBindValue(username);
    q.addBindValue(action);
    q.addBindValue(detail);
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    if (!q.exec())
        qWarning() << "log event failed:" << q.lastError().text();
}
