#include "mainwindow.h"

#include <QApplication>
#include <QFont>
#include <QPixmap>
#include <QTimer>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    application.setFont(QFont(QStringLiteral("Microsoft YaHei"), 10));
    MainWindow window;
    window.show();
    const QStringList arguments = application.arguments();
    if (arguments.contains(QStringLiteral("--demo"))) {
        window.startDemoMode();
    }
    const qsizetype screenshotIndex = arguments.indexOf(QStringLiteral("--screenshot"));
    if (screenshotIndex >= 0 && screenshotIndex + 1 < arguments.size()) {
        const QString outputPath = arguments[screenshotIndex + 1];
        QTimer::singleShot(300, &application, [&application, &window, outputPath]() {
            application.exit(window.grab().save(outputPath) ? 0 : 1);
        });
    } else if (arguments.contains(QStringLiteral("--smoke-test"))) {
        QTimer::singleShot(250, &application, &QApplication::quit);
    }
    return application.exec();
}
