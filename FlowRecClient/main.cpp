#include <QApplication>
#include <QQmlApplicationEngine>
#include <QTranslator>
#include <QLocale>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QTranslator translator;
    const QString qmPath = QCoreApplication::applicationDirPath() + "/FlowRecClient_zh_CN.qm";
    if (translator.load(qmPath))
        app.installTranslator(&translator);

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("FlowRecClient", "Main");

    return app.exec();
}
