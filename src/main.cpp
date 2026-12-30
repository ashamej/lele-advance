#include "ui/mainwindow.h"
#include "core/diagnostics/crashlogger.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QFont>
#include <QPalette>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setStyle(QStringLiteral("Fusion"));
    QPalette lightPal;
    lightPal.setColor(QPalette::Window, QColor(QStringLiteral("#FFF9EE")));
    lightPal.setColor(QPalette::WindowText, QColor(QStringLiteral("#1E1B24")));
    lightPal.setColor(QPalette::Base, QColor(QStringLiteral("#FFFFFF")));
    lightPal.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#F7F3EC")));
    lightPal.setColor(QPalette::Text, QColor(QStringLiteral("#1E1B24")));
    lightPal.setColor(QPalette::Button, QColor(QStringLiteral("#FFFFFF")));
    lightPal.setColor(QPalette::ButtonText, QColor(QStringLiteral("#1E1B24")));
    lightPal.setColor(QPalette::Highlight, QColor(QStringLiteral("#FF5D5D")));
    lightPal.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(lightPal);
    app.setApplicationName(QStringLiteral("LelePulse"));
    app.setApplicationDisplayName(QStringLiteral("乐乐声场 · Lele Pulse"));
    app.setOrganizationName(QStringLiteral("XuelianTech"));
    app.setWindowIcon(QIcon(QStringLiteral(":/images/app_icon.png")));
    CrashLogger::instance().install();

    QFont defaultFont(QStringLiteral("Microsoft YaHei UI"), 10);
    app.setFont(defaultFont);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("乐乐声场纯 Qt 6 本地桌面音乐播放器（F1-F12）"));
    parser.addHelpOption();
    QCommandLineOption skipIntroOpt(QStringLiteral("skip-intro"), QStringLiteral("跳过启动开场动画"));
    QCommandLineOption verifyUiOpt(QStringLiteral("verify-ui"), QStringLiteral("导出界面验收截图到指定目录"), QStringLiteral("dir"));
    parser.addOption(skipIntroOpt);
    parser.addOption(verifyUiOpt);
    parser.process(app);

    const bool skipIntro = parser.isSet(skipIntroOpt);
    const QString verifyDir = parser.value(verifyUiOpt);

    MainWindow win(skipIntro, verifyDir);
    win.show();
    return app.exec();
}
