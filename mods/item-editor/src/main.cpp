#include "app_controller.hpp"

#include <QApplication>
#include <QDateTime>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTextStream>

static QFile logFile;

void logToFile(QtMsgType type, const QMessageLogContext& ctx, const QString& msg) {
    QTextStream ts(&logFile);
    ts << QDateTime::currentDateTime().toString("hh:mm:ss.zzz") << " "
       << msg << "\n";
    ts.flush();
}

int main(int argc, char* argv[]) {
    logFile.setFileName("item-editor.log");
    logFile.open(QIODevice::WriteOnly | QIODevice::Truncate);
    qInstallMessageHandler(logToFile);
    qDebug() << "main() started";

    QApplication app(argc, argv);
    app.setApplicationName("Forge Item Editor");
    app.setApplicationVersion("1.0.0");
    qDebug() << "QApplication created";

    // Register C++ types for QML
    qmlRegisterType<ItemListModel>("Forge.Models", 1, 0, "ItemListModel");
    qDebug() << "types registered";

    AppController controller;
    qDebug() << "controller created, connected:" << controller.isConnected();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("controller", &controller);
    engine.rootContext()->setContextProperty("proxyModel", controller.proxyModel());
    qDebug() << "context properties set, loading QML...";

    engine.load(QUrl("qrc:/qml/MainWindow.qml"));
    if (engine.rootObjects().isEmpty()) {
        qCritical() << "QML failed to load, rootObjects is empty";
        return -1;
    }
    qDebug() << "QML loaded, entering event loop";

    return app.exec();
}
