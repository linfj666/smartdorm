#include "mainwindow.h"
#include "database.h"
#include "models.h"

#include <QApplication>
#include <QFont>
#include <QMessageBox>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("SmartDorm"));
    app.setApplicationDisplayName(QStringLiteral("智慧宿舍用电监测与安全提醒系统"));

    qRegisterMetaType<Reading>("Reading");
    qRegisterMetaType<AlarmEvent>("AlarmEvent");

    if (!Database::instance().initialize()) {
        QMessageBox::critical(nullptr, QStringLiteral("启动失败"),
                              QStringLiteral("数据库初始化失败，请检查程序目录写入权限。"));
        return 1;
    }

    app.setFont(QFont(QStringLiteral("Microsoft YaHei"), 9));

    MainWindow w;
    w.show();
    return app.exec();
}
