#pragma once
#include <QTextDocument>
#include <QTextCursor>
#include <QTextCharFormat>
#include <QTextBlockFormat>

namespace prompter {
constexpr int BlankFactor = QTextFormat::UserProperty+1;
constexpr int RowFactor = QTextFormat::UserProperty+2;
constexpr double DefaultBlankFactor=0.3;
constexpr double DefaultRowFactor=1.5;
// No selection means entire document. explicitBlank is a block position selected by the blank-line control.
void applyCharacter(QTextDocument &doc,QTextCursor cursor,const QTextCharFormat &patch);
void applyRowFactor(QTextDocument &doc,QTextCursor cursor,double value);
void applyAlignment(QTextDocument &doc,QTextCursor cursor,Qt::Alignment value);
bool applyBlankFactor(QTextDocument &doc,QTextCursor cursor,double value,int explicitBlank=-1);
double blankFactor(const QTextBlock &block);
double rowFactor(const QTextBlock &block);
}
