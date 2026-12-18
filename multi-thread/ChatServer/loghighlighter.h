#ifndef LOGHIGHLIGHTER_H
#define LOGHIGHLIGHTER_H

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

class ServerLogHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    explicit ServerLogHighlighter(QTextDocument* parent = nullptr);
    void setDarkTheme(bool dark);

protected:
    void highlightBlock(const QString& text) override;

private:
    struct Rule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };

    void rebuildRules();

    QVector<Rule> m_rules;
    bool m_dark = false;
};

#endif
