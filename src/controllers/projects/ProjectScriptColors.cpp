#include "ProjectScriptColors.h"

#include "calc/ProjectScript.h"

#include <QFont>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QVariantMap>

#include <algorithm>

ProjectScriptColors::ProjectScriptColors(QObject* parent)
    : QSyntaxHighlighter(parent)
{
    // Not at once: the text that changes is still in progress.
    connect(this, &ProjectScriptColors::colorsChanged, this, &QSyntaxHighlighter::rehighlight, Qt::QueuedConnection);
}

void ProjectScriptColors::setTarget(QQuickTextDocument* target)
{
    if (m_target == target) {
        return;
    }
    m_target = target;
    setDocument(target == nullptr ? nullptr : target->textDocument());
    emit targetChanged();
}

void ProjectScriptColors::highlightBlock(const QString& text)
{
    static const QRegularExpression names(QStringLiteral("\\[[^\\]]*\\]|\"[^\"]*\""));
    const auto start = static_cast<int>(ProjectScript::commentStart(text));
    const int line = currentBlock().blockNumber() + 1;
    const bool wrong = std::any_of(m_problems.cbegin(), m_problems.cend(), [line](const QVariant& problem) {
        return problem.toMap().value(QStringLiteral("line")).toInt() == line;
    });
    QTextCharFormat base;
    if (wrong) {
        base.setUnderlineStyle(QTextCharFormat::WaveUnderline);
        base.setUnderlineColor(m_error);
        base.setForeground(m_error);
        setFormat(0, start, base);
    }
    if (const auto length = static_cast<int>(ProjectScript::keywordLength(text)); length > 0) {
        QTextCharFormat format = base;
        format.setForeground(m_keyword);
        format.setFontWeight(QFont::Bold);
        setFormat(0, length, format);
    }
    auto matches = names.globalMatch(text.first(start));
    while (matches.hasNext()) {
        const auto match = matches.next();
        QTextCharFormat format = base;
        format.setForeground(m_name);
        setFormat(static_cast<int>(match.capturedStart()), static_cast<int>(match.capturedLength()), format);
    }
    if (start < text.size()) {
        QTextCharFormat format;
        format.setForeground(m_comment);
        format.setFontItalic(true);
        setFormat(start, static_cast<int>(text.size()) - start, format);
    }
}
