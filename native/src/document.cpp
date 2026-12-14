#include "document.hpp"
#include <QTextBlock>
#include <QVariant>
#include <algorithm>
#include <cmath>
#include <functional>

namespace prompter {
static void eachBlock(QTextDocument &doc,const QTextCursor &cursor,const std::function<void(QTextBlock)> &fn) {
    const int lo=cursor.hasSelection()?cursor.selectionStart():0;
    const int hi=cursor.hasSelection()?cursor.selectionEnd():doc.characterCount();
    const bool all=!cursor.hasSelection() || (lo==0 && hi==doc.characterCount()-1);
    for(QTextBlock b=doc.findBlock(lo);b.isValid();b=b.next()){
        if(!all && b.position()>=hi) break;
        fn(b);
    }
}
void applyCharacter(QTextDocument &doc,QTextCursor cursor,const QTextCharFormat &patch){
    const bool all=!cursor.hasSelection() || (cursor.selectionStart()==0 && cursor.selectionEnd()==doc.characterCount()-1);
    if(all) cursor.select(QTextCursor::Document);
    cursor.beginEditBlock();
    cursor.mergeCharFormat(patch);
    if(all) {
        QTextCharFormat defaults;
        defaults.setFont(doc.defaultFont());
        defaults.merge(patch);
        doc.setDefaultFont(defaults.font());
        // Preserve formatting of empty paragraphs and newly typed text.
        for(auto b=doc.begin();b.isValid();b=b.next()){
            QTextCursor bc(b); bc.mergeBlockCharFormat(patch);
        }
    }
    cursor.endEditBlock();
}
void applyRowFactor(QTextDocument &doc,QTextCursor cursor,double value){
    if(!std::isfinite(value))return;
    value=std::clamp(value,0.5,5.0);
    cursor.beginEditBlock();
    eachBlock(doc,cursor,[&](QTextBlock b){ QTextBlockFormat f; f.setProperty(RowFactor,value);f.setLineHeight(value*100,QTextBlockFormat::ProportionalHeight);QTextCursor(b).mergeBlockFormat(f); });
    cursor.endEditBlock();
}
void applyAlignment(QTextDocument &doc,QTextCursor cursor,Qt::Alignment value){
    cursor.beginEditBlock();
    eachBlock(doc,cursor,[&](QTextBlock b){QTextBlockFormat f;f.setAlignment(value);QTextCursor(b).mergeBlockFormat(f);});
    cursor.endEditBlock();
}
namespace {constexpr char GlobalBlankKey[]="prompterGlobalBlankFactor";}
double blankFactor(const QTextDocument &doc){
    bool ok=false;const double v=doc.property(GlobalBlankKey).toDouble(&ok);
    return ok&&std::isfinite(v)?std::clamp(v,0.0,10.0):DefaultBlankFactor;
}
bool setBlankFactor(QTextDocument &doc,double value){
    if(!std::isfinite(value))return false;
    value=std::clamp(value,0.0,10.0);
    if(value==blankFactor(doc))return false;
    // Document-wide setting survives new paragraphs and setPlainText.
    // Caller schedules a new layout revision.
    doc.setProperty(GlobalBlankKey,QVariant(value));return true;
}
double rowFactor(const QTextBlock &b){auto f=b.blockFormat();return f.hasProperty(RowFactor)?f.doubleProperty(RowFactor):DefaultRowFactor;}
}
