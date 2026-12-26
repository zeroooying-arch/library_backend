#include "mainwindow.h"

#include <QApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    QTranslator qtTranslator;
    const QString translationPath =
        QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    if (qtTranslator.load(QLocale(QLocale::Chinese, QLocale::China),
                          QStringLiteral("qtbase"), QStringLiteral("_"),
                          translationPath)) {
        a.installTranslator(&qtTranslator);
    }

    MainWindow w;
    w.show();
    return QApplication::exec();
}
