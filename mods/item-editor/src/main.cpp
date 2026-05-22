#include "app_controller.hpp"

#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Forge Item Editor");
    app.setApplicationVersion("1.0.0");

    // Register C++ types for QML
    qmlRegisterType<ItemListModel>("Forge.Models", 1, 0, "ItemListModel");

    AppController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("controller", &controller);
    engine.rootContext()->setContextProperty("proxyModel", controller.proxyModel());

    engine.load(QUrl("qrc:/qml/MainWindow.qml"));
    if (engine.rootObjects().isEmpty()) return -1;

    return app.exec();
}
