#pragma once
#include <QTextDocument>
#include <QTextCursor>
#include <QTextCharFormat>
#include <QTextBlockFormat>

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
}
