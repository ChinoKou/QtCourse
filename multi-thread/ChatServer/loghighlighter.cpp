#include "loghighlighter.h"

ServerLogHighlighter::ServerLogHighlighter(QTextDocument* parent) : QSyntaxHighlighter(parent) {
    rebuildRules();
}

void ServerLogHighlighter::setDarkTheme(bool dark) {
    if (m_dark == dark) {
        return;
    }
    m_dark = dark;
    rebuildRules();
    rehighlight();
}

void ServerLogHighlighter::highlightBlock(const QString& text) {
    for (const Rule& rule : m_rules) {
        QRegularExpressionMatchIterator it = rule.pattern.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch match = it.next();
            setFormat(match.capturedStart(), match.capturedLength(), rule.format);
        }
    }
}

void ServerLogHighlighter::rebuildRules() {
    m_rules.clear();

    auto addRule = [this](const QString& pattern, const QColor& lightCol, const QColor& darkCol, bool bold = false) {
        Rule rule;
        rule.pattern = QRegularExpression(pattern);
        rule.format.setForeground(m_dark ? darkCol : lightCol);
        if (bold) {
            rule.format.setFontWeight(QFont::Bold);
        }
        m_rules.append(rule);
    };

    addRule(QStringLiteral("^\\[\\d{2}:\\d{2}:\\d{2}\\.\\d{3}\\]"), QColor(0x64, 0x74, 0x8B), QColor(0x64, 0x74, 0x8B));
    addRule(QStringLiteral("\\[INFO\\]"), QColor(0x02, 0x84, 0xC7), QColor(0x38, 0xBD, 0xF8), true);
    addRule(QStringLiteral("\\[NET\\]"), QColor(0x0D, 0x94, 0x88), QColor(0x2D, 0xD4, 0xBF), true);
    addRule(QStringLiteral("\\[JOIN\\]"), QColor(0x05, 0x96, 0x69), QColor(0x34, 0xD3, 0x99), true);
    addRule(QStringLiteral("\\[LEAVE\\]"), QColor(0x47, 0x55, 0x69), QColor(0x94, 0xA3, 0xB8), true);
    addRule(QStringLiteral("\\[CHAT\\]"), QColor(0x4F, 0x46, 0xE5), QColor(0x81, 0x8C, 0xF8), true);
    addRule(QStringLiteral("\\[PRIVATE\\]"), QColor(0x7C, 0x3A, 0xED), QColor(0xC0, 0x84, 0xFC), true);
    addRule(QStringLiteral("\\[NOTICE\\]"), QColor(0x03, 0x69, 0xA1), QColor(0x60, 0xA5, 0xFA), true);
    addRule(QStringLiteral("\\[WARN\\]"), QColor(0xD9, 0x77, 0x06), QColor(0xFB, 0xBF, 0x24), true);
    addRule(QStringLiteral("\\[ERR\\]"), QColor(0xDC, 0x26, 0x26), QColor(0xF8, 0x71, 0x71), true);
    addRule(QStringLiteral("\\[池线程 0x[0-9a-fA-F]+\\]"), QColor(0x6D, 0x28, 0xD9), QColor(0xA7, 0x8B, 0xFA), true);
    addRule(QStringLiteral("\\[Socket线程 0x[0-9a-fA-F]+\\]"), QColor(0x0F, 0x76, 0x6E), QColor(0x5E, 0xEA, 0xD4));
}
