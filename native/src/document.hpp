#pragma once
#include <QTextDocument>
#include <QTextCursor>
#include <QTextCharFormat>
#include <QTextBlockFormat>
#include <QVector>
#include <QMimeData>

namespace prompter {
constexpr int RowFactor = QTextFormat::UserProperty+2;
constexpr double DefaultBlankFactor=0.3;
constexpr double DefaultRowFactor=1.5;
// No selection means entire document for character/paragraph styles. Blank spacing is document-wide.
void applyCharacter(QTextDocument &doc,QTextCursor cursor,const QTextCharFormat &patch);
void applyRowFactor(QTextDocument &doc,QTextCursor cursor,double value);
void applyAlignment(QTextDocument &doc,QTextCursor cursor,Qt::Alignment value);
bool setBlankFactor(QTextDocument &doc,double value);
double blankFactor(const QTextDocument &doc);
double rowFactor(const QTextBlock &block);
// Global choices are distinct from caret/selection and survive undo/redo.
QTextCharFormat globalBrushFormat(const QTextDocument &doc);
double globalRowFactor(const QTextDocument &doc);
Qt::Alignment globalAlignment(const QTextDocument &doc);
// For detached staging only (no history command).
void initializeGlobalChoices(QTextDocument &doc,const QTextCharFormat &brushes,double row,Qt::Alignment align);
// Apply only the formatting of a validated detached document with exactly
// the same text/paragraph structure. Retain native history and live identity.
// Caller supplies staged, supported formats; no text insertion/deletion.
bool applyStagedFormatting(QTextDocument &doc,const QTextDocument &staged);
// Clipboard insertion is atomic, bounded, and never inserts rich objects.
// PlainFallback means rich content was unsupported and its plain text used.
enum class PasteResult { Rejected, Plain, Rich, PlainFallback };
PasteResult pasteScript(QTextCursor &cursor,const QMimeData &source,bool keepFormatting);
// Literal, nonoverlapping UTF-16 matches. Explicit LF requires exact
// line separators; otherwise ignoreLineBreaks permits bridging them.
// Match ranges always refer to original document coordinates.
QString decodeSearchField(const QString &value);
struct LiteralMatch {int start=0,length=0;};
QVector<LiteralMatch> findLiteralMatches(const QTextDocument &doc,const QString &needle,Qt::CaseSensitivity sensitivity=Qt::CaseInsensitive,bool ignoreLineBreaks=true);
// -2: implicit cross-line match, require explicit newline query; -1: safety
// limit; both are all-or-nothing with no mutation. 0: no match; positive: replacements.
// onlyStart >= 0 requires an exact current match at that position.
int replaceLiteralMatches(QTextDocument &doc,const QString &needle,const QString &replacement,Qt::CaseSensitivity sensitivity=Qt::CaseInsensitive,int onlyStart=-1,bool ignoreLineBreaks=true);
}
