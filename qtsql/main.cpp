#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>

#include "masterview.h"

int main(int argc, char* argv[]) {
    QApplication a(argc, argv);
    QCommandLineParser parser;
    parser.addHelpOption();
    QCommandLineOption dbOption(QStringLiteral("db"), QStringLiteral("SQLite database file path."), QStringLiteral("path"));
    parser.addOption(dbOption);
    parser.process(a);

    MasterView w(parser.value(dbOption));
    w.show();
    return QApplication::exec();
}
