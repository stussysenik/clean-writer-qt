// Clean Writer — Qt/QML native target.
//
// The engine (muse/writer.h) is the single source of truth. WriterEngine wraps
// it as a QML singleton; main.cpp only boots the app and registers the type.
// All presentation lives in QML — this file stays a thin bootstrap seam.

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

#include "writer_engine.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("Clean Writer");
    app.setOrganizationName("clean-writer");

    QQuickStyle::setStyle("Basic");

    // Register the engine as a singleton — one instance shared across the app,
    // mirroring how the original lifts content/theme/syntax state to the root.
    qmlRegisterSingletonType<WriterEngine>("CleanWriter", 1, 0, "Engine",
        [](QQmlEngine *engine, QJSEngine *scriptEngine) -> QObject * {
            Q_UNUSED(engine);
            Q_UNUSED(scriptEngine);
            return new WriterEngine();
        });

    QQmlApplicationEngine qmlEngine;
    qmlEngine.loadFromModule("CleanWriter", "Main");

    if (qmlEngine.rootObjects().isEmpty()) return -1;
    return app.exec();
}
